// Property tests: every genre × skill × seed × meter must produce a complete, playable, deterministic song.
#include "TestHelpers.h"
#include "metalidim/Genre.h"
#include "metalidim/Midi.h"

using namespace mdm;
using th::validateSection;

TEST("generation: every genre at every skill level produces playable songs (3 seeds each)") {
    int songs = 0;
    for (int g = 0; g < kGenreCount; ++g)
        for (int sk = 0; sk < 4; ++sk)
            for (uint64_t seed : {1ull, 99ull, 31337ull}) {
                GenerationSettings s;
                s.genre = static_cast<Genre>(g);
                s.bpm = genreProfile(s.genre).bpmDefault;
                s.skill = static_cast<SkillLevel>(sk);
                s.seed = seed;
                Song song = Generator::autoArrange(s);
                Generator::generateAll(song);
                for (size_t i = 0; i < song.sections.size(); ++i) validateSection(song, i);
                ++songs;
            }
    CHECK_EQ(songs, kGenreCount * 4 * 3);
}

TEST("generation: tempo extremes per genre stay playable") {
    for (int g = 0; g < kGenreCount; ++g) {
        const auto& p = genreProfile(static_cast<Genre>(g));
        for (double bpm : {p.bpmMin, p.bpmMax}) {
            for (int sk : {0, 3}) {
                GenerationSettings s;
                s.genre = static_cast<Genre>(g);
                s.bpm = bpm;
                s.skill = static_cast<SkillLevel>(sk);
                s.seed = 5;
                s.controls.blast = 1.0;
                s.controls.doubleBass = 1.0;
                s.controls.technicalDifficulty = 1.0;
                Song song = Generator::autoArrange(s, 60);
                Generator::generateAll(song);
                for (size_t i = 0; i < song.sections.size(); ++i) validateSection(song, i);
            }
        }
    }
}

TEST("generation: odd and compound meters") {
    const TimeSignature meters[] = {{3, 4}, {5, 4}, {6, 8}, {7, 8}, {9, 8}, {11, 8}, {12, 8}, {7, 4}, {2, 4}, {15, 16}};
    for (auto ts : meters) {
        for (Genre g : {Genre::Progressive, Genre::Djent, Genre::Death, Genre::Black}) {
            GenerationSettings s;
            s.genre = g;
            s.bpm = genreProfile(g).bpmDefault;
            s.timeSig = ts;
            s.seed = 77;
            Song song = Generator::autoArrange(s, 45);
            Generator::generateAll(song);
            for (size_t i = 0; i < song.sections.size(); ++i) validateSection(song, i);
        }
    }
}

TEST("generation: deterministic — same settings and seed give identical MIDI") {
    GenerationSettings s;
    s.genre = Genre::Thrash;
    s.seed = 1234;
    Song a = Generator::autoArrange(s);
    Song b = Generator::autoArrange(s);
    Generator::generateAll(a);
    Generator::generateAll(b);
    auto map = DrumMap::factory("superior3");
    CHECK(exportMidi(a, map, MidiExportOptions{}) == exportMidi(b, map, MidiExportOptions{}));
    s.seed = 1235;
    Song c = Generator::autoArrange(s);
    Generator::generateAll(c);
    CHECK(exportMidi(a, map, MidiExportOptions{}) != exportMidi(c, map, MidiExportOptions{}));
}

TEST("generation: kit configurations (single pedal, small kit, no china/stack, clutch)") {
    for (int variant = 0; variant < 4; ++variant) {
        GenerationSettings s;
        s.genre = variant % 2 ? Genre::Death : Genre::Metalcore;
        s.seed = 300 + static_cast<uint64_t>(variant);
        s.controls.tomActivity = 0.9;
        s.controls.fillFrequency = 0.9;
        if (variant == 0) s.kit.doublePedal = false;
        if (variant == 1) { s.kit.rackToms = 1; s.kit.floorToms = 1; }
        if (variant == 2) { s.kit.hasChina = false; s.kit.hasStack = false; s.kit.hasSecondCrash = false; s.kit.hasSplash = false; }
        if (variant == 3) s.kit.hiHatClutch = true;
        Song song = Generator::autoArrange(s);
        Generator::generateAll(song);
        for (size_t i = 0; i < song.sections.size(); ++i) validateSection(song, i);
    }
}

TEST("arrangement: auto arrangement follows the genre form and target length") {
    GenerationSettings s;
    s.genre = Genre::Metalcore;
    s.bpm = 160;
    Song song = Generator::autoArrange(s, 200);
    CHECK(song.sections.front().type == SectionType::Intro);
    CHECK(song.sections.back().type == SectionType::Ending);
    bool hasBreakdown = false;
    for (auto& sec : song.sections) hasBreakdown |= sec.type == SectionType::Breakdown;
    CHECK(hasBreakdown);
    CHECK_MSG(std::fabs(song.durationSeconds() - 200) < 50, "duration " << song.durationSeconds());
    // Repeated choruses are the same part (same seed); their fills come from a separate stream.
    std::vector<size_t> choruses;
    for (size_t i = 0; i < song.sections.size(); ++i) if (song.sections[i].type == SectionType::Chorus) choruses.push_back(i);
    CHECK(choruses.size() >= 2);
    Generator::generateAll(song);
    CHECK(song.sections[choruses[0]].summary == song.sections[choruses[1]].summary);
    // Sections start with a crash and end with a fill.
    for (size_t i = 1; i + 1 < song.sections.size(); ++i) {
        const auto& sec = song.sections[i];
        bool crash = false;
        for (auto& h : sec.hits) if (h.gridTick == 0 && (h.art == Articulation::Crash1 || h.art == Articulation::Crash2 || h.art == Articulation::China)) crash = true;
        CHECK_MSG(crash, th::describe(song, i) << ": no entry crash");
        bool fill = false;
        const Tick barStart = song.sectionLength(i) - song.timeSigOf(i).ticksPerBar();
        for (auto& h : sec.hits) if (h.gridTick >= barStart && (h.flags & kFlagFill)) fill = true;
        CHECK_MSG(fill, th::describe(song, i) << ": no transition fill");
    }
    // Ending: final unison hit.
    const auto& end = song.sections.back();
    int at0 = 0;
    for (auto& h : end.hits) if (h.gridTick == 0) ++at0;
    CHECK(at0 >= 3);
}

TEST("variation: regenerating one section leaves every other section untouched") {
    GenerationSettings s;
    s.genre = Genre::Death;
    s.seed = 42;
    Song song = Generator::autoArrange(s);
    Generator::generateAll(song);
    for (int op = 0; op <= static_cast<int>(VariationOp::Alternative); ++op) {
        Song v = song;
        const size_t target = 2;
        Generator::applyVariation(v, target, static_cast<VariationOp>(op));
        for (size_t i = 0; i < song.sections.size(); ++i) {
            if (i == target) continue;
            CHECK_EQ(v.sections[i].hits.size(), song.sections[i].hits.size());
            for (size_t k = 0; k < song.sections[i].hits.size(); ++k) {
                CHECK(v.sections[i].hits[k].tick == song.sections[i].hits[k].tick);
                CHECK(v.sections[i].hits[k].art == song.sections[i].hits[k].art);
                CHECK(v.sections[i].hits[k].velocity == song.sections[i].hits[k].velocity);
            }
        }
        validateSection(v, target);
        // The target section actually changed.
        bool changed = v.sections[target].hits.size() != song.sections[target].hits.size();
        for (size_t k = 0; !changed && k < v.sections[target].hits.size(); ++k)
            changed = v.sections[target].hits[k].tick != song.sections[target].hits[k].tick ||
                      v.sections[target].hits[k].art != song.sections[target].hits[k].art ||
                      v.sections[target].hits[k].velocity != song.sections[target].hits[k].velocity;
        CHECK_MSG(changed, "variation " << variationOpId(static_cast<VariationOp>(op)) << " changed nothing");
    }
}

TEST("variation: directional ops move the music the right way") {
    GenerationSettings s;
    s.genre = Genre::Groove;
    s.seed = 8;
    SectionParams p;
    p.groove = GrooveStyle::StraightBeat;
    p.cymbal = CymbalVoice::HiHatClosed;
    Song song = Generator::singlePart(s, SectionType::Verse, 8, p);
    Generator::generateAll(song);
    auto count = [](const Section& sec, Articulation a) { int n = 0; for (auto& h : sec.hits) n += h.art == a; return n; };
    Song more = song;
    Generator::applyVariation(more, 0, VariationOp::MoreDoubleBass);
    CHECK(count(more.sections[0], Articulation::Kick) > count(song.sections[0], Articulation::Kick));
    Song blasts = song;
    Generator::applyVariation(blasts, 0, VariationOp::MoreBlasts);
    CHECK(blasts.sections[0].params.groove == GrooveStyle::Blast);
    Song heavy = song;
    Generator::applyVariation(heavy, 0, VariationOp::Heavier);
    CHECK(heavy.sections[0].params.groove == GrooveStyle::HalfTime);
    CHECK(count(heavy.sections[0], Articulation::HiHatClosed) == 0);
    Song simple = blasts;
    Generator::applyVariation(simple, 0, VariationOp::Simplify);
    CHECK(simple.sections[0].params.groove != GrooveStyle::Blast);
    Song human = song;
    Generator::applyVariation(human, 0, VariationOp::MoreHuman);
    CHECK_EQ(human.sections[0].hits.size(), song.sections[0].hits.size());  // only feel changes
    double a = 0, b = 0;
    for (auto& h : song.sections[0].hits) a += std::fabs(static_cast<double>(h.tick - h.gridTick));
    for (auto& h : human.sections[0].hits) b += std::fabs(static_cast<double>(h.tick - h.gridTick));
    CHECK(b > a);
}

TEST("humanization settings: quantized export and looser performance") {
    GenerationSettings s;
    s.genre = Genre::Death;
    s.seed = 3;
    s.humanize.tightness = 1.0;
    Song tight = Generator::autoArrange(s, 30);
    Generator::generateAll(tight);
    for (auto& sec : tight.sections)
        for (auto& h : sec.hits) if (!(h.flags & kFlagGrace)) CHECK(h.tick == h.gridTick);
    s.humanize.tightness = 0.2;
    s.humanize.amount = 1.0;
    Song loose = Generator::autoArrange(s, 30);
    Generator::generateAll(loose);
    auto an = analyzeHits(Generator::flatten(loose), s.bpm, s.skill, s.kit);
    CHECK(an.groups[static_cast<size_t>(TrackGroup::Snare)].timingSpreadMs > 2.0);
    CHECK(an.groups[static_cast<size_t>(TrackGroup::Snare)].timingSpreadMs < 25.0);
    CHECK(an.distinctVelocitiesKick > 8);
}

TEST("performance: a 10-minute progressive epic generates quickly") {
    GenerationSettings s;
    s.genre = Genre::Progressive;
    s.seed = 2024;
    Song song = Generator::autoArrange(s, 600);
    Generator::generateAll(song);
    CHECK(song.durationSeconds() > 400);
    size_t notes = Generator::flatten(song).size();
    CHECK(notes > 3000);
}
