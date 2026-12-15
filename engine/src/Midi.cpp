#include "metalidim/Midi.h"

#include <algorithm>
#include <cmath>
#include <deque>
#include <fstream>
#include <map>
#include <stdexcept>

namespace mdm {

namespace {

struct Ev {
    Tick tick;
    int order;              // 0 = meta, 1 = note off, 2 = note on (sorting at the same tick)
    std::vector<uint8_t> data;
};

void vlq(std::vector<uint8_t>& out, uint32_t v) {
    uint8_t buf[5];
    int n = 0;
    buf[n++] = v & 0x7F;
    while ((v >>= 7)) buf[n++] = static_cast<uint8_t>((v & 0x7F) | 0x80);
    while (n--) out.push_back(buf[n]);
}

void be32(std::vector<uint8_t>& o, uint32_t v) { for (int s = 24; s >= 0; s -= 8) o.push_back(static_cast<uint8_t>(v >> s)); }
void be16(std::vector<uint8_t>& o, uint16_t v) { o.push_back(static_cast<uint8_t>(v >> 8)); o.push_back(static_cast<uint8_t>(v)); }

Ev metaText(Tick t, uint8_t type, const std::string& s) {
    Ev e{t, 0, {0xFF, type}};
    vlq(e.data, static_cast<uint32_t>(s.size()));
    e.data.insert(e.data.end(), s.begin(), s.end());
    return e;
}
Ev metaTempo(Tick t, double bpm) {
    uint32_t us = static_cast<uint32_t>(std::lround(60000000.0 / std::clamp(bpm, 10.0, 999.0)));
    return Ev{t, 0, {0xFF, 0x51, 0x03, static_cast<uint8_t>(us >> 16), static_cast<uint8_t>(us >> 8), static_cast<uint8_t>(us)}};
}
Ev metaTimeSig(Tick t, TimeSignature ts) {
    uint8_t dd = 0;
    for (int d = ts.den; d > 1; d >>= 1) ++dd;
    return Ev{t, 0, {0xFF, 0x58, 0x04, static_cast<uint8_t>(ts.num), dd, 24, 8}};
}

std::vector<uint8_t> trackChunk(std::vector<Ev> evs) {
    std::stable_sort(evs.begin(), evs.end(), [](const Ev& a, const Ev& b) {
        if (a.tick != b.tick) return a.tick < b.tick;
        return a.order < b.order;
    });
    std::vector<uint8_t> body;
    Tick last = 0;
    for (const auto& e : evs) {
        vlq(body, static_cast<uint32_t>(e.tick - last));
        last = e.tick;
        body.insert(body.end(), e.data.begin(), e.data.end());
    }
    body.insert(body.end(), {0x00, 0xFF, 0x2F, 0x00});
    std::vector<uint8_t> chunk = {'M', 'T', 'r', 'k'};
    be32(chunk, static_cast<uint32_t>(body.size()));
    chunk.insert(chunk.end(), body.begin(), body.end());
    return chunk;
}

struct OutNote { Tick on; Tick off; int note; int vel; TrackGroup group; };

}  // namespace

std::vector<uint8_t> exportMidi(const Song& song, const DrumMap& map, const MidiExportOptions& opt, MidiExportStats* statsOut) {
    MidiExportStats stats;
    if (song.sections.empty()) throw std::runtime_error("song has no sections");
    const size_t a = static_cast<size_t>(std::clamp(opt.firstSection, 0, static_cast<int>(song.sections.size()) - 1));
    const size_t b = opt.lastSection < 0 ? song.sections.size() - 1
                                         : static_cast<size_t>(std::clamp(opt.lastSection, static_cast<int>(a), static_cast<int>(song.sections.size()) - 1));
    std::vector<Hit> hits = Generator::flattenRange(song, a, b);
    const Tick base = song.sectionStart(a);
    Tick rs = 0, re = song.sectionStart(b + 1) - base;
    if (opt.rangeStart >= 0) { rs = opt.rangeStart; re = opt.rangeEnd > rs ? opt.rangeEnd : re; }

    // Tempo and meter maps.
    std::vector<TempoChange> tempos;
    std::vector<MeterChange> meters;
    for (size_t i = a; i <= b; ++i) {
        Tick t = song.sectionStart(i) - base;
        double bpm = song.bpmOf(i);
        TimeSignature ts = song.timeSigOf(i);
        Tick tt = std::max<Tick>(0, t - rs);
        if (t >= re) break;
        if (tempos.empty() || std::fabs(tempos.back().bpm - bpm) > 1e-6) {
            if (!tempos.empty() && tempos.back().tick == tt) tempos.back().bpm = bpm; else tempos.push_back({tt, bpm});
        }
        if (meters.empty() || !(meters.back().ts == ts)) {
            if (!meters.empty() && meters.back().tick == tt) meters.back().ts = ts; else meters.push_back({tt, ts});
        }
    }

    // Notes.
    std::vector<OutNote> notes;
    for (const Hit& h : hits) {
        if (h.gridTick < rs || h.gridTick >= re) continue;
        const int note = map.noteFor(h.art);
        if (note < 0) { stats.notesSkippedUnmapped++; continue; }
        Tick on = (opt.humanized ? h.tick : h.gridTick) - rs;
        if (on < 0) on = 0;
        const Tick len = opt.fixedNoteLength > 0 ? opt.fixedNoteLength : std::max(1, h.length);
        notes.push_back({on, on + len, note, std::clamp<int>(h.velocity, 1, 127), groupOf(h.art)});
    }
    std::sort(notes.begin(), notes.end(), [](const OutNote& x, const OutNote& y) {
        if (x.note != y.note) return x.note < y.note;
        return x.on < y.on;
    });
    std::vector<OutNote> clean;
    for (const auto& n : notes) {
        if (!clean.empty() && clean.back().note == n.note && clean.back().on == n.on) {
            clean.back().vel = std::max(clean.back().vel, n.vel);
            clean.back().off = std::max(clean.back().off, n.off);
            stats.duplicatesMerged++;
            continue;
        }
        if (!clean.empty() && clean.back().note == n.note && clean.back().off > n.on) {
            clean.back().off = n.on;  // a drum note ends where the next one on the same key begins
            stats.overlapsTrimmed++;
        }
        clean.push_back(n);
    }
    const uint8_t ch = static_cast<uint8_t>(std::clamp(map.channel, 1, 16) - 1);

    auto noteEvents = [&](std::vector<Ev>& evs, int groupFilter) {
        for (const auto& n : clean) {
            if (groupFilter >= 0 && static_cast<int>(n.group) != groupFilter) continue;
            evs.push_back(Ev{n.on, 2, {static_cast<uint8_t>(0x90 | ch), static_cast<uint8_t>(n.note), static_cast<uint8_t>(n.vel)}});
            evs.push_back(Ev{n.off, 1, {static_cast<uint8_t>(0x80 | ch), static_cast<uint8_t>(n.note), 0x40}});
            stats.notesWritten++;
        }
    };
    auto conductor = [&](std::vector<Ev>& evs) {
        if (opt.includeTempo) for (const auto& t : tempos) evs.push_back(metaTempo(t.tick, t.bpm));
        if (opt.includeTimeSignature) for (const auto& m : meters) evs.push_back(metaTimeSig(m.tick, m.ts));
    };

    std::vector<std::vector<uint8_t>> chunks;
    if (opt.format == 0) {
        std::vector<Ev> evs;
        evs.push_back(metaText(0, 0x03, opt.trackName));
        conductor(evs);
        noteEvents(evs, -1);
        chunks.push_back(trackChunk(evs));
    } else {
        std::vector<Ev> cond;
        cond.push_back(metaText(0, 0x03, song.title));
        conductor(cond);
        chunks.push_back(trackChunk(cond));
        if (opt.splitTracks) {
            for (int g = 0; g < static_cast<int>(TrackGroup::Count); ++g) {
                bool any = false;
                for (const auto& n : clean) if (static_cast<int>(n.group) == g) { any = true; break; }
                if (!any) continue;
                std::vector<Ev> evs;
                evs.push_back(metaText(0, 0x03, std::string(groupName(static_cast<TrackGroup>(g)))));
                noteEvents(evs, g);
                chunks.push_back(trackChunk(evs));
            }
        } else {
            std::vector<Ev> evs;
            evs.push_back(metaText(0, 0x03, opt.trackName));
            noteEvents(evs, -1);
            chunks.push_back(trackChunk(evs));
        }
    }

    std::vector<uint8_t> out = {'M', 'T', 'h', 'd'};
    be32(out, 6);
    be16(out, static_cast<uint16_t>(opt.format == 0 ? 0 : 1));
    be16(out, static_cast<uint16_t>(chunks.size()));
    be16(out, static_cast<uint16_t>(kPPQ));
    for (const auto& c : chunks) out.insert(out.end(), c.begin(), c.end());
    if (statsOut) *statsOut = stats;
    return out;
}

bool writeFile(const std::string& path, const std::vector<uint8_t>& bytes) {
    std::ofstream f(path, std::ios::binary);
    if (!f) return false;
    f.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    return static_cast<bool>(f);
}

std::vector<uint8_t> readFileBytes(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) throw std::runtime_error("cannot open " + path);
    return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
}

MidiFileInfo readMidi(const std::vector<uint8_t>& d) {
    MidiFileInfo info;
    size_t p = 0;
    auto need = [&](size_t n) { if (p + n > d.size()) throw std::runtime_error("truncated MIDI file"); };
    auto u32 = [&]() { need(4); uint32_t v = (uint32_t(d[p]) << 24) | (uint32_t(d[p + 1]) << 16) | (uint32_t(d[p + 2]) << 8) | d[p + 3]; p += 4; return v; };
    auto u16 = [&]() { need(2); uint16_t v = static_cast<uint16_t>((d[p] << 8) | d[p + 1]); p += 2; return v; };
    need(4);
    if (std::string(d.begin(), d.begin() + 4) != "MThd") throw std::runtime_error("not a MIDI file (missing MThd)");
    p = 4;
    uint32_t hlen = u32();
    if (hlen < 6) throw std::runtime_error("bad MIDI header");
    info.format = u16();
    int ntracks = u16();
    int division = u16();
    if (division & 0x8000) throw std::runtime_error("SMPTE time division is not supported");
    info.ppq = division;
    p = 8 + hlen;
    for (int tr = 0; tr < ntracks; ++tr) {
        need(8);
        std::string id(d.begin() + static_cast<long>(p), d.begin() + static_cast<long>(p) + 4);
        p += 4;
        uint32_t len = u32();
        need(len);
        if (id != "MTrk") { p += len; --tr; continue; }
        const size_t end = p + len;
        info.trackCount++;
        info.trackNames.emplace_back();
        Tick t = 0;
        uint8_t running = 0;
        bool sawEnd = false;
        std::map<std::pair<int, int>, std::deque<size_t>> open;  // (channel, note) → indices into notes
        auto vread = [&]() {
            uint32_t v = 0;
            for (int i = 0; i < 4; ++i) {
                if (p >= end) throw std::runtime_error("truncated delta time");
                uint8_t c = d[p++];
                v = (v << 7) | (c & 0x7F);
                if (!(c & 0x80)) return v;
            }
            throw std::runtime_error("variable-length quantity too long");
        };
        while (p < end) {
            t += vread();
            if (sawEnd) info.problems.push_back("events after end-of-track in track " + std::to_string(tr));
            if (p >= end) throw std::runtime_error("truncated event");
            uint8_t st = d[p];
            if (st & 0x80) { ++p; if (st < 0xF0) running = st; }
            else if (running) st = running;
            else throw std::runtime_error("data byte without status");
            if (st == 0xFF) {
                if (p >= end) throw std::runtime_error("truncated meta event");
                uint8_t type = d[p++];
                uint32_t l = vread();
                if (p + l > end) throw std::runtime_error("truncated meta event");
                if (type == 0x2F) sawEnd = true;
                else if (type == 0x03) info.trackNames.back() = std::string(d.begin() + static_cast<long>(p), d.begin() + static_cast<long>(p + l));
                else if (type == 0x51 && l == 3) {
                    uint32_t us = (uint32_t(d[p]) << 16) | (uint32_t(d[p + 1]) << 8) | d[p + 2];
                    info.tempos.push_back({t, 60000000.0 / us});
                } else if (type == 0x58 && l >= 2) {
                    info.meters.push_back({t, TimeSignature{d[p], 1 << d[p + 1]}});
                }
                p += l;
                continue;
            }
            if (st == 0xF0 || st == 0xF7) { uint32_t l = vread(); p += l; continue; }
            const int hi = st & 0xF0, ch = st & 0x0F;
            const int nbytes = (hi == 0xC0 || hi == 0xD0) ? 1 : 2;
            if (p + static_cast<size_t>(nbytes) > end) throw std::runtime_error("truncated channel event");
            const int d1 = d[p], d2 = nbytes > 1 ? d[p + 1] : 0;
            p += static_cast<size_t>(nbytes);
            if (hi == 0x90 && d2 > 0) {
                info.notes.push_back({t, 0, d1, d2, ch, tr});
                open[{ch, d1}].push_back(info.notes.size() - 1);
            } else if (hi == 0x80 || (hi == 0x90 && d2 == 0)) {
                auto& q = open[{ch, d1}];
                if (q.empty()) { info.problems.push_back("note-off without note-on (note " + std::to_string(d1) + ")"); continue; }
                info.notes[q.front()].length = t - info.notes[q.front()].tick;
                q.pop_front();
            }
        }
        if (!sawEnd) info.problems.push_back("missing end-of-track in track " + std::to_string(tr));
        for (auto& kv : open)
            if (!kv.second.empty()) info.problems.push_back("hanging note " + std::to_string(kv.first.second));
        p = end;
    }
    std::stable_sort(info.notes.begin(), info.notes.end(), [](const MidiNote& x, const MidiNote& y) { return x.tick < y.tick; });
    return info;
}

std::vector<Hit> hitsFromMidi(const MidiFileInfo& info, const DrumMap& map, int* unknown) {
    std::vector<Hit> out;
    int unk = 0;
    const double scale = info.ppq > 0 ? static_cast<double>(kPPQ) / info.ppq : 1.0;
    for (const auto& n : info.notes) {
        Articulation a;
        if (!map.articulationForNote(n.note, a)) { ++unk; continue; }
        Hit h;
        h.tick = h.gridTick = static_cast<Tick>(std::llround(static_cast<double>(n.tick) * scale));
        h.art = a;
        h.velocity = h.baseVelocity = static_cast<uint8_t>(std::clamp(n.velocity, 1, 127));
        h.length = std::max(1, static_cast<int>(std::llround(static_cast<double>(n.length) * scale)));
        h.flags = kFlagUser;
        out.push_back(h);
    }
    if (unknown) *unknown = unk;
    return out;
}

}  // namespace mdm
