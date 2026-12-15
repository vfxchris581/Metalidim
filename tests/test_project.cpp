#include <cmath>
#include <cstdio>

#include "TestFramework.h"
#include "metalidim/Project.h"

using namespace mdm;

TEST("project: save/load round trip preserves settings, sections and every hit") {
    GenerationSettings s;
    s.genre = Genre::TechDeath;
    s.bpm = 212;
    s.timeSig = {7, 8};
    s.skill = SkillLevel::ExtremeTechnical;
    s.kit.rackToms = 2;
    s.kit.hiHatClutch = true;
    s.controls.blast = 0.9;
    s.humanize.tightness = 0.85;
    s.seed = 0xFFFFFFFFFFFFull;  // larger than a double can hold exactly? (no: < 2^53) — still string-encoded
    Song song = Generator::autoArrange(s, 40);
    song.sections[1].params.groove = GrooveStyle::Blast;
    song.sections[1].params.blast = BlastStyle::Gravity;
    song.sections[1].locked = true;
    song.sections[2].hasBpm = true;
    song.sections[2].bpm = 150;
    Generator::generateAll(song);
    const std::string path = "metalidim_test_project.mdm";
    DrumMap custom = DrumMap::factory("gm");
    custom.name = "Custom";
    saveProject(path, song, &custom);
    DrumMap loadedMap;
    bool hasMap = false;
    Song r = loadProject(path, &loadedMap, &hasMap);
    std::remove(path.c_str());
    CHECK(hasMap);
    CHECK(loadedMap.name == "Custom");
    CHECK(r.settings.genre == Genre::TechDeath);
    CHECK(r.settings.bpm == 212);
    CHECK(r.settings.timeSig == (TimeSignature{7, 8}));
    CHECK(r.settings.skill == SkillLevel::ExtremeTechnical);
    CHECK(r.settings.kit.rackToms == 2);
    CHECK(r.settings.kit.hiHatClutch);
    CHECK(r.settings.seed == s.seed);
    CHECK(std::fabs(r.settings.controls.blast - 0.9) < 1e-9);
    CHECK_EQ(r.sections.size(), song.sections.size());
    for (size_t i = 0; i < song.sections.size(); ++i) {
        const auto& a = song.sections[i];
        const auto& b = r.sections[i];
        CHECK(a.type == b.type);
        CHECK_EQ(a.bars, b.bars);
        CHECK(a.seed == b.seed);
        CHECK(a.id == b.id);
        CHECK(a.locked == b.locked);
        CHECK(a.hasBpm == b.hasBpm);
        CHECK(a.params.groove == b.params.groove);
        CHECK(a.params.blast == b.params.blast);
        CHECK_EQ(a.hits.size(), b.hits.size());
        for (size_t k = 0; k < a.hits.size(); ++k) {
            CHECK(a.hits[k].tick == b.hits[k].tick);
            CHECK(a.hits[k].gridTick == b.hits[k].gridTick);
            CHECK(a.hits[k].art == b.hits[k].art);
            CHECK(a.hits[k].velocity == b.hits[k].velocity);
            CHECK(a.hits[k].limb == b.hits[k].limb);
            CHECK(a.hits[k].flags == b.hits[k].flags);
        }
    }
    // Regenerating a loaded project gives the same performance as the original (deterministic seeds).
    Song again = r;
    Generator::generateSection(again, 3);
    CHECK_EQ(again.sections[3].hits.size(), song.sections[3].hits.size());
}

TEST("project: presets and drum map files") {
    GenerationSettings s;
    s.genre = Genre::Djent;
    s.controls.grooveComplexity = 0.95;
    savePreset("metalidim_test.mdmpreset", "Polymeter madness", s);
    std::string name;
    auto r = loadPreset("metalidim_test.mdmpreset", &name);
    std::remove("metalidim_test.mdmpreset");
    CHECK(name == "Polymeter madness");
    CHECK(r.genre == Genre::Djent);
    CHECK(std::fabs(r.controls.grooveComplexity - 0.95) < 1e-9);
    auto m = DrumMap::factory("rsdrums");
    saveDrumMap("metalidim_test.mdmap", m);
    auto m2 = loadDrumMap("metalidim_test.mdmap");
    std::remove("metalidim_test.mdmap");
    CHECK(m2.noteFor(Articulation::Kick) == 24);
    CHECK_THROWS(loadProject("does-not-exist.mdm"));
    CHECK_THROWS(songFromJson(Json::parse("{\"format\":\"metalidim-project\",\"version\":99}")));
}

TEST("project: malformed values are clamped, unknown fields ignored") {
    Json j = Json::parse(R"({"format":"metalidim-project","version":1,"settings":{"bpm":9999,"genre":"nope",
        "timeSignature":[0,3],"skill":17,"controls":{"intensity":5}},"sections":[{"type":"verse","bars":-4,"hits":[],"params":{}}]})");
    Song s = songFromJson(j);
    CHECK(s.settings.bpm == 400);
    CHECK(s.settings.timeSig == (TimeSignature{4, 4}));
    CHECK(s.settings.skill == SkillLevel::ExtremeTechnical);
    CHECK(s.settings.controls.intensity == 1.0);
    CHECK_EQ(s.sections[0].bars, 1);
}
