#include <algorithm>
#include <cmath>
#include <map>
#include <set>

#include "TestFramework.h"
#include "metalidim/Analysis.h"
#include "metalidim/DrumMap.h"
#include "metalidim/Midi.h"
#include "metalidim/Song.h"

using namespace mdm;

TEST("drum maps: factory presets are complete and internally consistent") {
    auto maps = DrumMap::factoryMaps();
    CHECK(maps.size() >= 140);
    std::set<std::string> ids;
    for (const auto& m : maps) CHECK_MSG(ids.insert(m.id).second, "duplicate map id " << m.id);
    for (const auto& m : maps) {
        CHECK_MSG(m.validate().empty(), m.id << ": " << (m.validate().empty() ? "" : m.validate()[0]));
        // The core kit always resolves; optional pieces (pedal, chokes) may be absent in a layout.
        for (int i = 0; i < kArticulationCount; ++i) {
            auto a = static_cast<Articulation>(i);
            const int n = m.noteFor(a);
            CHECK_MSG(n >= -1 && n <= 127, m.id << " " << articulationName(a));
            const bool optional = a == Articulation::Crash1Choke || a == Articulation::Crash2Choke ||
                                  a == Articulation::HiHatPedal || a == Articulation::HiHatPedalSplash;
            if (!optional) CHECK_MSG(n >= 0, m.id << " " << articulationName(a) << " has no note");
        }
        CHECK(m.channel == 10);
    }
}

TEST("drum maps: verified factory notes from published maps") {
    auto sd = DrumMap::factory("superior3");
    CHECK_EQ(sd.noteFor(Articulation::Kick), 36);
    CHECK_EQ(sd.noteFor(Articulation::SnareCenter), 38);
    CHECK_EQ(sd.noteFor(Articulation::SnareRimshot), 40);
    CHECK_EQ(sd.noteFor(Articulation::HiHatPedal), 21);
    CHECK_EQ(sd.noteFor(Articulation::RideBell), 53);
    CHECK_EQ(sd.noteFor(Articulation::China), 52);
    auto ssd = DrumMap::factory("ssd5");
    CHECK_EQ(ssd.noteFor(Articulation::HiHatPedal), 44);
    CHECK_EQ(ssd.noteFor(Articulation::China), 31);
    CHECK_EQ(ssd.noteFor(Articulation::Crash1), 55);
    auto rs = DrumMap::factory("rsdrums");
    CHECK_EQ(rs.noteFor(Articulation::Kick), 24);
    CHECK_EQ(rs.noteFor(Articulation::SnareCenter), 26);
    CHECK_EQ(rs.noteFor(Articulation::Tom1), 38);
    CHECK_EQ(rs.noteFor(Articulation::Stack), 60);
    // Unmapped articulations fall back sensibly.
    CHECK_EQ(rs.noteFor(Articulation::RideEdge), rs.noteFor(Articulation::RideBow));
    CHECK_EQ(sd.noteFor(Articulation::Splash), sd.noteFor(Articulation::Crash1));
    CHECK_EQ(sd.noteFor(Articulation::Stack), sd.noteFor(Articulation::China));
    CHECK_EQ(sd.noteFor(Articulation::Crash1Choke), 83);  // Crash 1 mute in the SD3 layout
    CHECK_THROWS(DrumMap::factory("nope"));
}

TEST("drum maps: edit, JSON round trip, reverse lookup, transpose") {
    auto m = DrumMap::factory("ssd5");
    m.id = "my-ssd";
    m.name = "My SSD";
    m[Articulation::Crash1Choke].note = 90;
    m[Articulation::China].note = 99;
    Json j = Json::parse(m.toJson().dump(2));
    DrumMap r = DrumMap::fromJson(j);
    CHECK(r.name == "My SSD");
    for (int i = 0; i < kArticulationCount; ++i)
        CHECK_EQ(r.entries[static_cast<size_t>(i)].note, m.entries[static_cast<size_t>(i)].note);
    Articulation a;
    CHECK(r.articulationForNote(99, a));
    CHECK(a == Articulation::China);
    CHECK(r.articulationForNote(38, a));
    CHECK(a == Articulation::SnareCenter);  // not the ghost alias
    r.transpose(12);
    CHECK_EQ(r.noteFor(Articulation::Kick), 48);
    CHECK_THROWS(DrumMap::fromJson(Json::parse("{\"format\":\"other\"}")));
    m[Articulation::Tom1].note = 36;  // clash with kick
    CHECK(!m.validate().empty());
}

namespace {
Song smallSong(uint64_t seed, double bpm = 180) {
    GenerationSettings s;
    s.genre = Genre::Death;
    s.bpm = bpm;
    s.seed = seed;
    Song song = Generator::autoArrange(s, 60);
    Generator::generateAll(song);
    return song;
}
}  // namespace

TEST("midi: type 1 export reads back with identical notes, tempo and meter") {
    Song song = smallSong(5);
    auto map = DrumMap::factory("superior3");
    MidiExportOptions o;
    MidiExportStats st;
    auto bytes = exportMidi(song, map, o, &st);
    MidiFileInfo info = readMidi(bytes);
    CHECK(info.problems.empty());
    CHECK_EQ(info.format, 1);
    CHECK_EQ(info.ppq, kPPQ);
    CHECK_EQ(info.trackCount, 2);
    CHECK_EQ(static_cast<int>(info.notes.size()), st.notesWritten);
    CHECK(!info.tempos.empty());
    CHECK(std::fabs(info.tempos[0].bpm - 180) < 0.01);
    CHECK(info.meters[0].ts == (TimeSignature{4, 4}));
    // Every exported note corresponds to a hit.
    auto hits = Generator::flatten(song);
    int mapped = 0;
    for (auto& h : hits) if (map.noteFor(h.art) >= 0) ++mapped;
    CHECK_EQ(mapped, st.notesWritten + st.duplicatesMerged);
    std::set<std::pair<Tick, int>> seen;
    for (auto& n : info.notes) {
        CHECK(n.velocity >= 1 && n.velocity <= 127);
        CHECK(n.length > 0);
        CHECK(n.channel == 9);
        CHECK_MSG(seen.insert({n.tick, n.note}).second, "duplicate note " << n.note << " at " << n.tick);
    }
}

TEST("midi: type 0, split tracks, grid export, channel and fixed length") {
    Song song = smallSong(6);
    auto map = DrumMap::factory("gm");
    map.channel = 1;
    MidiExportOptions o;
    o.format = 0;
    o.humanized = false;
    o.fixedNoteLength = 60;
    auto info = readMidi(exportMidi(song, map, o));
    CHECK_EQ(info.format, 0);
    CHECK_EQ(info.trackCount, 1);
    for (auto& n : info.notes) {
        CHECK(n.channel == 0);
        CHECK(n.tick % 10 == 0);  // grid positions (all generator grids are multiples of 10 ticks)
        CHECK(n.length <= 60);
    }
    MidiExportOptions s;
    s.splitTracks = true;
    auto split = readMidi(exportMidi(song, map, s));
    CHECK(split.trackCount >= 5);  // conductor + kick, snare, cymbals, toms (+ hats)
    CHECK(std::find(split.trackNames.begin(), split.trackNames.end(), "Kick") != split.trackNames.end());
    CHECK(std::find(split.trackNames.begin(), split.trackNames.end(), "Snare") != split.trackNames.end());
}

TEST("midi: section and range export; tempo changes per section") {
    Song song = smallSong(7);
    song.sections[1].hasBpm = true;
    song.sections[1].bpm = 140;
    Generator::generateSection(song, 1);
    auto map = DrumMap::factory("superior3");
    MidiExportOptions o;
    auto full = readMidi(exportMidi(song, map, o));
    CHECK(full.tempos.size() >= 2);
    o.firstSection = o.lastSection = 1;
    auto one = readMidi(exportMidi(song, map, o));
    CHECK(std::fabs(one.tempos[0].bpm - 140) < 0.01);
    for (auto& n : one.notes) CHECK(n.tick < song.sectionLength(1) + kPPQ);
    MidiExportOptions r;
    r.rangeStart = kPPQ * 2;
    r.rangeEnd = kPPQ * 4;
    auto part = readMidi(exportMidi(song, map, r));
    for (auto& n : part.notes) CHECK(n.tick < kPPQ * 2 + kPPQ / 2);
}

TEST("midi: reader rejects garbage and reports structural problems") {
    CHECK_THROWS(readMidi({1, 2, 3}));
    CHECK_THROWS(readMidi({'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, 0, 96, 'M', 'T', 'r', 'k', 0, 0, 0, 10, 0}));
    // A note-on without note-off.
    std::vector<uint8_t> f = {'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, 0, 96,
                              'M', 'T', 'r', 'k', 0, 0, 0, 8, 0, 0x99, 36, 100, 0, 0xFF, 0x2F, 0};
    auto info = readMidi(f);
    CHECK(!info.problems.empty());
}

TEST("midi: import back into hits through the drum map") {
    Song song = smallSong(8);
    auto map = DrumMap::factory("ssd5");
    auto info = readMidi(exportMidi(song, map, MidiExportOptions{}));
    int unknown = -1;
    auto hits = hitsFromMidi(info, map, &unknown);
    CHECK_EQ(unknown, 0);
    CHECK_EQ(hits.size(), info.notes.size());
    auto an = analyzeMidi(info, map, SkillLevel::Professional, KitConfig{});
    CHECK(an.totalNotes == static_cast<int>(info.notes.size()));
    CHECK(an.groups[static_cast<size_t>(TrackGroup::Kick)].count > 0);
}
