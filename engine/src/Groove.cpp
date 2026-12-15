// Groove rendering: cymbal lines, backbeats, ghost notes, riff-locked kicks and the groove vocabulary.
#include <algorithm>
#include <cmath>

#include "Patterns.h"

namespace mdm {
namespace detail {

Hit& Sink::add(Tick t, Articulation a, int vel, Limb l, uint16_t flags) {
    Hit h;
    h.tick = h.gridTick = t;
    h.art = a;
    vel = std::clamp(vel, 1, 127);
    h.velocity = h.baseVelocity = static_cast<uint8_t>(vel);
    h.limb = l;
    h.flags = flags;
    out_.push_back(h);
    return out_.back();
}

bool BarContext::hasKitPiece(Articulation a) const { return substitute(*this, a) == a; }

Limb BarContext::takeFoot() {
    if (!kit->doublePedal) return Limb::RightFoot;
    Limb f = *nextFoot;
    *nextFoot = (f == Limb::RightFoot) ? Limb::LeftFoot : Limb::RightFoot;
    return f;
}

Articulation substitute(const BarContext& c, Articulation a) {
    const KitConfig& k = *c.kit;
    using A = Articulation;
    for (int guard = 0; guard < 6; ++guard) {
        switch (a) {
            case A::Stack: if (!k.hasStack) { a = k.hasChina ? A::China : A::Crash2; continue; } break;
            case A::China: if (!k.hasChina) { a = A::Crash2; continue; } break;
            case A::Splash: if (!k.hasSplash) { a = A::Crash1; continue; } break;
            case A::Crash2: if (!k.hasSecondCrash) { a = A::Crash1; continue; } break;
            case A::Crash2Choke: if (!k.hasSecondCrash) { a = A::Crash1Choke; continue; } break;
            case A::Tom3: if (k.rackToms < 3) { a = A::Tom2; continue; } break;
            case A::Tom2: if (k.rackToms < 2) { a = A::Tom1; continue; } break;
            case A::Tom1: if (k.rackToms < 1) { a = A::FloorTom1; continue; } break;
            case A::FloorTom2: if (k.floorToms < 2) { a = A::FloorTom1; continue; } break;
            case A::FloorTom1: if (k.floorToms < 1) { a = k.rackToms >= 3 ? A::Tom3 : (k.rackToms == 2 ? A::Tom2 : A::Tom1); continue; } break;
            default: break;
        }
        break;
    }
    return a;
}

Articulation cymbalArticulation(const BarContext& c, CymbalVoice v) {
    using A = Articulation;
    A a = A::HiHatClosed;
    switch (v) {
        case CymbalVoice::HiHatClosed: a = A::HiHatClosed; break;
        case CymbalVoice::HiHatOpen: a = A::HiHatOpen; break;
        case CymbalVoice::Ride: a = A::RideBow; break;
        case CymbalVoice::RideBell: a = A::RideBell; break;
        case CymbalVoice::China: a = A::China; break;
        case CymbalVoice::Crash: a = c.style ? c.style->crashA : A::Crash1; break;
        case CymbalVoice::Stack: a = A::Stack; break;
        default: break;
    }
    return substitute(c, a);
}

Motif makeMotif(GrooveStyle g, const Meter& m, Rng& rng, double complexity, double density) {
    Motif mo;
    const int barSteps = m.sixteenthsPerBar();
    if (g == GrooveStyle::Djent) {
        // An odd-length cell that cycles across the barline (polymeter), reset by phrase.
        std::vector<double> w = {1.0 - complexity * 0.5, 1.0, 0.4 + complexity, 0.2 + complexity, complexity * 0.6};
        const int lens[] = {3, 5, 7, 9, 11};
        int len = lens[rng.weighted(w)];
        mo.steps = len;
        mo.cells.assign(static_cast<size_t>(len), 0);
        mo.cells[0] = 2;
        for (int i = 1; i < len; ++i) mo.cells[static_cast<size_t>(i)] = rng.chance(0.25 + 0.4 * density) ? 1 : 0;
        // Leave a gap before the cycle restarts so the figure is audible.
        mo.cells[static_cast<size_t>(len - 1)] = 0;
        return mo;
    }
    // Beat cells (4 sixteenths). Breakdowns use gappier, chuggier cells.
    struct Cell { const char* p; double w; double cplx; };
    static const Cell grooveCells[] = {
        {"X...", 5, 0.0}, {"X.X.", 3, 0.1}, {"X..X", 2.5, 0.3}, {"..X.", 2, 0.2}, {"...X", 1.5, 0.4},
        {"XX..", 1.5, 0.4}, {"X.XX", 1.2, 0.6}, {"....", 2, 0.0}, {".X.X", 0.6, 0.8}, {"XXX.", 0.6, 0.7}};
    static const Cell brkCells[] = {
        {"X...", 4, 0.0}, {"XX..", 3, 0.2}, {"X.X.", 2, 0.1}, {"XXX.", 2, 0.4}, {"X..X", 2, 0.4},
        {"....", 2.5, 0.0}, {"..XX", 1.2, 0.5}, {"XXXX", 1.5, 0.3}, {".XXX", 0.8, 0.7}, {"X.XX", 1.4, 0.5}};
    const bool brk = (g == GrooveStyle::Breakdown);
    const Cell* cells = brk ? brkCells : grooveCells;
    const int nCells = 10;
    const int bars = rng.chance(0.5) ? 2 : 1;
    mo.steps = barSteps * bars;
    mo.cells.assign(static_cast<size_t>(mo.steps), 0);
    for (int beat = 0; beat * 4 < mo.steps; ++beat) {
        std::vector<double> w;
        for (int i = 0; i < nCells; ++i) {
            double x = cells[i].w;
            x *= 1.0 - std::abs(cells[i].cplx - complexity) * 0.8;
            int count = 0; for (int k = 0; k < 4; ++k) count += cells[i].p[k] == 'X';
            x *= 0.4 + (count / 4.0) * density * 1.6 + (count == 0 ? (1.0 - density) : 0);
            w.push_back(std::max(0.01, x));
        }
        const Cell& ch = cells[rng.weighted(w)];
        for (int k = 0; k < 4; ++k) {
            int st = beat * 4 + k;
            if (st >= mo.steps) break;
            if (ch.p[k] == 'X') mo.cells[static_cast<size_t>(st)] = (k == 0) ? 2 : 1;
        }
    }
    // Every bar of the motif starts on the one.
    for (int b = 0; b < bars; ++b) mo.cells[static_cast<size_t>(b * barSteps)] = 2;
    return mo;
}

void renderCymbalLine(BarContext& c, CymbalVoice v, int perQuarter, Tick from, Tick to, Rng& rng, Sink& s) {
    if (perQuarter <= 0) return;
    const Tick step = kPPQ / perQuarter;
    const Articulation base = cymbalArticulation(c, v);
    const bool isHat = base == Articulation::HiHatClosed || base == Articulation::HiHatTight;
    const bool heavy = base == Articulation::China || base == Articulation::Crash1 || base == Articulation::Crash2 ||
                       base == Articulation::Stack;
    const Meter& m = *c.meter;
    for (Tick t = c.barStart; t < c.barEnd(); t += step) {
        if (t < from || t >= to) continue;
        const Tick pos = t - c.barStart;
        const double w = m.metricWeight(pos);
        Articulation a = base;
        int vel;
        if (heavy) vel = static_cast<int>(100 + 18 * w);
        else if (isHat) vel = static_cast<int>(70 + 45 * w);
        else vel = static_cast<int>(82 + 30 * w);
        uint16_t flags = pos == 0 ? kFlagDownbeat : kFlagNone;
        if (c.style->rideBellAccents && (base == Articulation::RideBow) && pos % kPPQ == 0) {
            a = Articulation::RideBell;
            vel += 6;
        }
        // Open-hat pickup into the next bar on varied bars.
        if (isHat && c.style->openHatPickups && c.variation > 0 && t + step >= c.barEnd() && pos % kEighth == 0) {
            a = Articulation::HiHatOpen;
            vel = 104;
            flags |= kFlagAccent;
        }
        if (isHat && v == CymbalVoice::HiHatClosed && perQuarter >= 4 && pos % kEighth != 0 && c.ctl.cymbalActivity < 0.7)
            a = substitute(c, Articulation::HiHatTight);
        if (w >= 0.7) flags |= kFlagAccent;
        s.add(t, a, vel + rng.range(-2, 2), Limb::RightHand, flags);
    }
}

namespace {

void addBackbeats(BarContext& c, const std::vector<Tick>& positions, Tick from, Tick to, Sink& s, int vel = 118) {
    for (Tick p : positions) {
        Tick t = c.barStart + p;
        if (t >= from && t < to) s.add(t, c.style->backbeat, vel, Limb::LeftHand, kFlagBackbeat | kFlagAccent);
    }
}

void addGhosts(BarContext& c, const std::vector<Tick>& snarePositions, Tick from, Tick to, Rng& rng, Sink& s) {
    if (!c.hum.ghostNotes || c.style->ghostDensity == 0) return;
    // Ghost notes need time for the left hand to come down from the backbeat.
    if (c.stepRate(kSixteenth) > c.limits.handSinglesPerSec * 0.95) return;
    const double p = 0.18 * c.style->ghostDensity * (0.5 + c.ctl.snareComplexity);
    for (Tick t = c.barStart; t < c.barEnd(); t += kSixteenth) {
        if (t < from || t >= to) continue;
        const Tick pos = t - c.barStart;
        if (pos % kEighth == 0) continue;  // ghosts live on the e and a
        bool nearBackbeat = false, onSnare = false;
        for (Tick bp : snarePositions) {
            if (bp == pos) onSnare = true;
            if (std::llabs(bp - pos) == kSixteenth) nearBackbeat = true;
        }
        if (onSnare) continue;
        double prob = nearBackbeat ? p * 1.4 : p * 0.6;
        if (rng.chance(prob)) s.add(t, Articulation::SnareGhost, 34 + rng.range(0, 14), Limb::LeftHand, kFlagGhost);
    }
}

void motifKicks(BarContext& c, Tick from, Tick to, Sink& s, Rng& rng, double keepProb, const std::vector<Tick>& avoid,
                bool alternateFeet) {
    const Motif& mo = c.style->motif;
    const int barSteps = c.meter->sixteenthsPerBar();
    for (int i = 0; i < barSteps; ++i) {
        Tick t = c.barStart + static_cast<Tick>(i) * kSixteenth;
        if (t < from || t >= to) continue;
        uint8_t m = mo.at(c.globalStep0 + i);
        if (!m) continue;
        bool skip = false;
        for (Tick a : avoid) if (a == t - c.barStart) skip = true;
        if (skip) continue;
        if (m == 1 && !rng.chance(keepProb)) continue;
        // Consecutive 16th kicks need two feet unless the tempo allows one.
        Limb foot = Limb::RightFoot;
        if (alternateFeet) {
            const bool prevHit = i > 0 && mo.at(c.globalStep0 + i - 1);
            if (prevHit) {
                foot = c.takeFoot();
            } else {
                // A new figure starts on the lead foot; the other foot follows.
                foot = c.leadFoot();
                *c.nextFoot = c.leadRight ? Limb::LeftFoot : Limb::RightFoot;
            }
        }
        s.add(t, Articulation::Kick, m == 2 ? 114 : 104, foot, m == 2 ? kFlagAccent : kFlagNone);
    }
}

void hatFootOnBackbeats(BarContext& c, Tick from, Tick to, Sink& s) {
    for (Tick p : c.meter->pulses()) {
        Tick t = c.barStart + p;
        if (t >= from && t < to && p != 0) s.add(t, Articulation::HiHatPedal, 70, Limb::LeftFoot, kFlagNone);
    }
}

int defaultRate(BarContext& c, int fallback) { return c.style->cymbalRate > 0 ? c.style->cymbalRate : fallback; }

}  // namespace

void renderGroove(BarContext& c, Tick from, Tick to, Rng& rng, Sink& s) {
    const Meter& m = *c.meter;
    SectionStyle& st = *c.style;
    const double cx = c.ctl.grooveComplexity;
    using GS = GrooveStyle;
    switch (st.groove) {
        case GS::Blast:
            renderBlast(c, st.blast, from, to, rng, s);
            return;
        case GS::StraightBeat: {
            renderCymbalLine(c, st.cymbal, defaultRate(c, 2), from, to, rng, s);
            addBackbeats(c, m.backbeats(), from, to, s);
            std::vector<Tick> kicks;
            for (size_t i = 0; i < m.pulses().size(); i += 2) kicks.push_back(m.pulses()[i]);
            for (Tick p : kicks) if (c.barStart + p >= from && c.barStart + p < to)
                s.add(c.barStart + p, Articulation::Kick, p == 0 ? 116 : 108, Limb::RightFoot, kFlagAccent);
            if (cx > 0.3) {
                std::vector<Tick> avoid = m.backbeats();
                for (Tick k : kicks) avoid.push_back(k);
                motifKicks(c, from, to, s, rng, 0.3 + cx * 0.6, avoid, c.kit->doublePedal && cx > 0.6);
            }
            addGhosts(c, m.backbeats(), from, to, rng, s);
            if (st.cymbal != CymbalVoice::HiHatClosed && st.cymbal != CymbalVoice::HiHatOpen && cx > 0.4)
                hatFootOnBackbeats(c, from, to, s);
            return;
        }
        case GS::HalfTime:
        case GS::Doom: {
            const bool doom = st.groove == GS::Doom;
            renderCymbalLine(c, st.cymbal, defaultRate(c, doom ? 1 : 2), from, to, rng, s);
            addBackbeats(c, {m.halfTimeSnare()}, from, to, s, doom ? 122 : 118);
            if (from <= c.barStart) s.add(c.barStart, Articulation::Kick, 118, Limb::RightFoot, kFlagAccent);
            std::vector<Tick> avoid = {0, m.halfTimeSnare()};
            motifKicks(c, from, to, s, rng, doom ? 0.25 + cx * 0.3 : 0.45 + cx * 0.5, avoid,
                       c.kit->doublePedal && !doom);
            if (!doom) addGhosts(c, {m.halfTimeSnare()}, from, to, rng, s);
            if (doom && c.variation > 0 && c.ctl.tomActivity > 0.3) {
                // Heavy tom pickups into the next bar.
                Tick t = c.barEnd() - kEighth;
                if (t >= from && t < to) {
                    s.add(t, substitute(c, Articulation::FloorTom1), 112, Limb::RightHand, kFlagAccent);
                    s.add(t, substitute(c, Articulation::Tom2), 108, Limb::LeftHand, kFlagAccent);
                }
            }
            if (st.cymbal != CymbalVoice::HiHatClosed && st.cymbal != CymbalVoice::HiHatOpen)
                hatFootOnBackbeats(c, from, to, s);
            return;
        }
        case GS::DoubleTime: {
            renderCymbalLine(c, st.cymbal, defaultRate(c, 2), from, to, rng, s);
            std::vector<Tick> snares;
            for (Tick t = kEighth; t < m.barTicks(); t += kPPQ) snares.push_back(t);
            addBackbeats(c, snares, from, to, s, 112);
            for (Tick p : m.pulses())
                if (c.barStart + p >= from && c.barStart + p < to)
                    s.add(c.barStart + p, Articulation::Kick, 112, Limb::RightFoot, kFlagAccent);
            if (cx > 0.4) motifKicks(c, from, to, s, rng, cx * 0.5, snares, c.kit->doublePedal);
            return;
        }
        case GS::ThrashSkank: {
            // Kick + cymbal on the downbeat 8ths, snare on every upbeat 8th.
            const int rate = defaultRate(c, c.ctl.cymbalActivity > 0.65 ? 2 : 1);
            renderCymbalLine(c, st.cymbal, rate, from, to, rng, s);
            for (Tick t = c.barStart; t < c.barEnd(); t += kEighth) {
                if (t < from || t >= to) continue;
                const Tick pos = t - c.barStart;
                if ((pos / kEighth) % 2 == 0) {
                    s.add(t, Articulation::Kick, pos % kPPQ == 0 ? 114 : 108, Limb::RightFoot, kFlagAccent);
                    // Doubled kicks ("1-e") on complex bars.
                    if (c.kit->doublePedal && cx > 0.55 && rng.chance((cx - 0.5) * 0.6) && t + kSixteenth < to)
                        s.add(t + kSixteenth, Articulation::Kick, 100, Limb::LeftFoot, kFlagNone);
                } else {
                    s.add(t, c.style->backbeat, pos % kPPQ == kEighth ? 112 : 108, Limb::LeftHand, kFlagBackbeat);
                }
            }
            return;
        }
        case GS::DBeat: {
            renderCymbalLine(c, st.cymbal, defaultRate(c, 2), from, to, rng, s);
            // K . S K | K . S .   (in 8ths, per half bar)
            static const char* pat = "K.SKK.S.";
            for (Tick t = c.barStart; t < c.barEnd(); t += kEighth) {
                if (t < from || t >= to) continue;
                int i = static_cast<int>(((t - c.barStart) / kEighth) % 8);
                if (pat[i] == 'K') s.add(t, Articulation::Kick, 112, Limb::RightFoot, kFlagAccent);
                if (pat[i] == 'S') s.add(t, c.style->backbeat, 116, Limb::LeftHand, kFlagBackbeat | kFlagAccent);
            }
            return;
        }
        case GS::DoubleBass:
        case GS::Gallop: {
            const int rate = defaultRate(c, c.ctl.cymbalActivity > 0.6 ? 2 : 1);
            renderCymbalLine(c, st.cymbal, rate, from, to, rng, s);
            addBackbeats(c, m.backbeats(), from, to, s);
            KickPattern k = st.kick;
            if (st.groove == GS::Gallop && (k == KickPattern::Straight16 || k == KickPattern::Groove || k == KickPattern::Auto))
                k = KickPattern::Gallop;
            renderKickPattern(c, k, from, to, rng, s, 108);
            return;
        }
        case GS::Breakdown: {
            const int rate = defaultRate(c, 1);
            CymbalVoice v = st.cymbal;
            // Cymbal hits lock to the motif accents for weight.
            renderCymbalLine(c, v, rate, from, to, rng, s);
            addBackbeats(c, {m.halfTimeSnare()}, from, to, s, 124);
            motifKicks(c, from, to, s, rng, 0.85, {}, c.kit->doublePedal);
            return;
        }
        case GS::Djent: {
            renderCymbalLine(c, st.cymbal, defaultRate(c, 1), from, to, rng, s);
            if (st.djentHalfTime) addBackbeats(c, {m.halfTimeSnare()}, from, to, s, 120);
            else addBackbeats(c, m.backbeats(), from, to, s, 118);
            motifKicks(c, from, to, s, rng, 0.92, {}, c.kit->doublePedal);
            addGhosts(c, st.djentHalfTime ? std::vector<Tick>{m.halfTimeSnare()} : m.backbeats(), from, to, rng, s);
            return;
        }
        case GS::Polyrhythm: {
            // Accented cymbal every `polyGroup` 16ths over a 4/4 backbeat.
            const Articulation cym = cymbalArticulation(c, st.cymbal);
            const int barSteps = m.sixteenthsPerBar();
            for (int i = 0; i < barSteps; ++i) {
                Tick t = c.barStart + static_cast<Tick>(i) * kSixteenth;
                if (t < from || t >= to) continue;
                int g = (c.globalStep0 + i) % st.polyGroup;
                if (g == 0) s.add(t, cym, 112, Limb::RightHand, kFlagAccent);
                else if (c.ctl.cymbalActivity > 0.6 && i % 2 == 0)
                    s.add(t, substitute(c, Articulation::RideBow), 80, Limb::RightHand, kFlagNone);
            }
            addBackbeats(c, st.djentHalfTime ? std::vector<Tick>{m.halfTimeSnare()} : m.backbeats(), from, to, s);
            for (int i = 0; i < barSteps; ++i) {
                Tick t = c.barStart + static_cast<Tick>(i) * kSixteenth;
                if (t < from || t >= to) continue;
                if ((c.globalStep0 + i) % st.polyGroup == 0)
                    s.add(t, Articulation::Kick, 112, Limb::RightFoot, kFlagAccent);
            }
            return;
        }
        case GS::TomGroove: {
            const Articulation floor = substitute(c, Articulation::FloorTom1);
            const Articulation high = substitute(c, Articulation::Tom2);
            for (Tick t = c.barStart; t < c.barEnd(); t += kEighth) {
                if (t < from || t >= to) continue;
                const Tick pos = t - c.barStart;
                s.add(t, floor, pos % kPPQ == 0 ? 112 : 92, Limb::RightHand, pos % kPPQ == 0 ? kFlagAccent : kFlagNone);
            }
            for (Tick p : m.backbeats())
                if (c.barStart + p >= from && c.barStart + p < to)
                    s.add(c.barStart + p, c.style->backbeat, 116, Limb::LeftHand, kFlagBackbeat | kFlagAccent);
            for (Tick t = c.barStart + kSixteenth * 3; t < c.barEnd(); t += kPPQ) {
                if (t >= from && t < to && rng.chance(0.35 + 0.4 * c.ctl.tomActivity))
                    s.add(t, high, 96, Limb::LeftHand, kFlagNone);
            }
            motifKicks(c, from, to, s, rng, 0.7, {}, c.kit->doublePedal);
            return;
        }
        default:
            renderCymbalLine(c, st.cymbal, 2, from, to, rng, s);
            addBackbeats(c, m.backbeats(), from, to, s);
            return;
    }
}

}  // namespace detail
}  // namespace mdm
