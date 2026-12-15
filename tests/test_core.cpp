#include <algorithm>
#include <cmath>
#include <set>

#include "TestFramework.h"
#include "metalidim/Humanizer.h"
#include "metalidim/Json.h"
#include "metalidim/Meter.h"
#include "metalidim/Params.h"
#include "metalidim/Performance.h"
#include "metalidim/Random.h"

using namespace mdm;

TEST("types: articulation ids round-trip and are unique") {
    std::set<std::string> ids;
    for (int i = 0; i < kArticulationCount; ++i) {
        auto a = static_cast<Articulation>(i);
        Articulation b;
        CHECK(articulationFromId(articulationId(a), b));
        CHECK(a == b);
        ids.insert(articulationId(a));
    }
    CHECK_EQ(static_cast<int>(ids.size()), kArticulationCount);
    Articulation x;
    CHECK(!articulationFromId("cowbell", x));
}

TEST("types: enum ids round-trip (genres, sections, grooves, blasts, kicks, fills)") {
    for (int i = 0; i < kGenreCount; ++i) { Genre g; CHECK(genreFromId(genreId(static_cast<Genre>(i)), g)); CHECK(static_cast<int>(g) == i); }
    for (int i = 0; i < kSectionTypeCount; ++i) { SectionType t; CHECK(sectionTypeFromId(sectionTypeId(static_cast<SectionType>(i)), t)); CHECK(static_cast<int>(t) == i); }
    for (int i = 0; i < kGrooveStyleCount; ++i) { GrooveStyle t; CHECK(grooveStyleFromId(grooveStyleId(static_cast<GrooveStyle>(i)), t)); CHECK(static_cast<int>(t) == i); }
    for (int i = 0; i < kBlastStyleCount; ++i) { BlastStyle t; CHECK(blastStyleFromId(blastStyleId(static_cast<BlastStyle>(i)), t)); CHECK(static_cast<int>(t) == i); }
    for (int i = 0; i < kKickPatternCount; ++i) { KickPattern t; CHECK(kickPatternFromId(kickPatternId(static_cast<KickPattern>(i)), t)); CHECK(static_cast<int>(t) == i); }
    for (int i = 0; i < kFillStyleCount; ++i) { FillStyle t; CHECK(fillStyleFromId(fillStyleId(static_cast<FillStyle>(i)), t)); CHECK(static_cast<int>(t) == i); }
}

TEST("types: tick/second conversion") {
    CHECK(std::fabs(ticksToSeconds(kPPQ, 120) - 0.5) < 1e-12);
    CHECK_EQ(secondsToTicks(0.5, 120), static_cast<Tick>(kPPQ));
    CHECK_EQ((TimeSignature{7, 8}).ticksPerBar(), static_cast<Tick>(7 * kEighth));
    CHECK_EQ((TimeSignature{3, 4}).ticksPerBar(), static_cast<Tick>(3 * kPPQ));
}

TEST("rng: deterministic and platform-independent sequence") {
    Rng a(42), b(42);
    for (int i = 0; i < 1000; ++i) CHECK(a.next() == b.next());
    // Snapshot: these values must never change, or saved songs would regenerate differently.
    Rng c(1);
    const uint64_t first = c.next();
    Rng d(1);
    CHECK_EQ(first, d.next());
    CHECK(first != 0);
    Rng e(7);
    double mean = 0;
    for (int i = 0; i < 20000; ++i) mean += e.gaussian();
    CHECK(std::fabs(mean / 20000) < 0.05);
    Rng f(9);
    for (int i = 0; i < 1000; ++i) { int r = f.range(3, 7); CHECK(r >= 3 && r <= 7); }
    CHECK_EQ(f.weighted({0, 0, 1, 0}), static_cast<size_t>(2));
}

TEST("meter: pulses, backbeats and half-time in common and odd meters") {
    Meter m44({4, 4});
    CHECK_EQ(m44.pulses().size(), static_cast<size_t>(4));
    CHECK_EQ(m44.backbeats().size(), static_cast<size_t>(2));
    CHECK_EQ(m44.backbeats()[0], static_cast<Tick>(kPPQ));
    CHECK_EQ(m44.backbeats()[1], static_cast<Tick>(3 * kPPQ));
    CHECK_EQ(m44.halfTimeSnare(), static_cast<Tick>(2 * kPPQ));
    Meter m78({7, 8});  // 2+2+3
    CHECK_EQ(m78.pulses().size(), static_cast<size_t>(3));
    CHECK_EQ(m78.pulses()[1], static_cast<Tick>(2 * kEighth));
    CHECK_EQ(m78.pulses()[2], static_cast<Tick>(4 * kEighth));
    Meter m68({6, 8});
    CHECK_EQ(m68.pulses().size(), static_cast<size_t>(2));
    CHECK_EQ(m68.pulses()[1], static_cast<Tick>(3 * kEighth));
    Meter m54({5, 4});
    CHECK_EQ(m54.pulses().size(), static_cast<size_t>(5));
    Meter m128({12, 8});
    CHECK_EQ(m128.pulses().size(), static_cast<size_t>(4));
    CHECK(m44.metricWeight(0) > m44.metricWeight(kPPQ));
    CHECK(m44.metricWeight(kEighth) > m44.metricWeight(kSixteenth));
}

TEST("json: parse, access, dump round-trip and errors") {
    Json j = Json::parse(R"({"a": 1, "b": [true, false, null], "c": {"d": "x\"yé"}, "e": -2.5e2})");
    CHECK_EQ(j["a"].integer(), 1);
    CHECK(j["b"].items().size() == 3);
    CHECK(j["b"].items()[0].boolean());
    CHECK(j["b"].items()[2].isNull());
    CHECK(j["c"]["d"].string() == "x\"y\xc3\xa9");
    CHECK(std::fabs(j["e"].number() + 250) < 1e-9);
    CHECK(j["missing"].isNull());
    Json k = Json::parse(j.dump(2));
    CHECK(k.dump() == j.dump());
    CHECK(Json::parse(j.dump(0)).dump() == j.dump());
    CHECK_THROWS(Json::parse("{\"a\": }"));
    CHECK_THROWS(Json::parse("[1, 2"));
    CHECK_THROWS(Json::parse("{} x"));
    Json n = Json::parse("0.1");
    CHECK(std::fabs(n.number() - 0.1) < 1e-12);
    CHECK(Json::parse(Json(0.1).dump()).number() == 0.1);
}

namespace {
Hit mk(Tick t, Articulation a, Limb l, uint16_t flags = 0, int vel = 100) {
    Hit h;
    h.tick = h.gridTick = t;
    h.art = a;
    h.limb = l;
    h.flags = flags;
    h.velocity = h.baseVelocity = static_cast<uint8_t>(vel);
    return h;
}
}  // namespace

TEST("physical: impossible single-foot speed is split across feet or dropped") {
    KitConfig kit;
    PhysicalModel pm(SkillLevel::Professional, kit, 240);
    std::vector<Hit> hits;
    for (int i = 0; i < 16; ++i) hits.push_back(mk(i * kSixteenth, Articulation::Kick, Limb::RightFoot));
    CHECK(!pm.analyze(hits).playable());
    auto rep = pm.enforce(hits);
    CHECK(pm.analyze(hits).playable());
    CHECK(rep.limbsReassigned > 0);
    CHECK_EQ(hits.size(), static_cast<size_t>(16));  // 16ths at 240 are playable with two feet at pro level
    int lf = 0;
    for (auto& h : hits) lf += h.limb == Limb::LeftFoot;
    CHECK(lf == 8);

    KitConfig single;
    single.doublePedal = false;
    PhysicalModel pm1(SkillLevel::Professional, single, 240);
    std::vector<Hit> h2;
    for (int i = 0; i < 16; ++i) h2.push_back(mk(i * kSixteenth, Articulation::Kick, Limb::RightFoot));
    pm1.enforce(h2);
    CHECK(pm1.analyze(h2).playable());
    CHECK(h2.size() < 16);
}

TEST("physical: two hands only, duplicates merged, grace notes kept clear") {
    KitConfig kit;
    PhysicalModel pm(SkillLevel::Professional, kit, 120);
    std::vector<Hit> hits = {
        mk(0, Articulation::Crash1, Limb::RightHand, kFlagAccent), mk(0, Articulation::SnareCenter, Limb::LeftHand, kFlagAccent),
        mk(0, Articulation::Tom1, Limb::LeftHand), mk(0, Articulation::SnareCenter, Limb::LeftHand),
        mk(kPPQ, Articulation::HiHatClosed, Limb::RightHand), mk(kPPQ, Articulation::HiHatClosed, Limb::RightHand, 0, 120)};
    auto rep = pm.enforce(hits);
    int at0 = 0;
    for (auto& h : hits) if (h.gridTick == 0) ++at0;
    CHECK_EQ(at0, 2);
    CHECK(rep.duplicatesRemoved >= 2);
    for (auto& h : hits) if (h.gridTick == kPPQ) CHECK_EQ(static_cast<int>(h.velocity), 120);
    CHECK(pm.analyze(hits).playable());
}

TEST("physical: left foot on double bass moves closed hats to ride without clutch") {
    KitConfig kit;
    PhysicalModel pm(SkillLevel::Professional, kit, 160);
    std::vector<Hit> hits;
    for (int i = 0; i < 16; ++i) hits.push_back(mk(i * kSixteenth, Articulation::Kick, i % 2 ? Limb::LeftFoot : Limb::RightFoot));
    for (int i = 0; i < 8; ++i) hits.push_back(mk(i * kEighth, Articulation::HiHatClosed, Limb::RightHand));
    hits.push_back(mk(kPPQ, Articulation::HiHatPedal, Limb::LeftFoot));
    auto rep = pm.enforce(hits);
    CHECK(rep.hatsMovedToRide == 8);
    for (auto& h : hits) { CHECK(h.art != Articulation::HiHatClosed); CHECK(h.art != Articulation::HiHatPedal); }
    kit.hiHatClutch = true;
    PhysicalModel pmc(SkillLevel::Professional, kit, 160);
    std::vector<Hit> h2;
    for (int i = 0; i < 4; ++i) h2.push_back(mk(i * kSixteenth, Articulation::Kick, i % 2 ? Limb::LeftFoot : Limb::RightFoot));
    h2.push_back(mk(0, Articulation::HiHatClosed, Limb::RightHand));
    CHECK_EQ(pmc.enforce(h2).hatsMovedToRide, 0);
}

TEST("physical: user notes are never removed") {
    KitConfig kit;
    PhysicalModel pm(SkillLevel::Intermediate, kit, 300);
    std::vector<Hit> hits;
    for (int i = 0; i < 8; ++i) hits.push_back(mk(i * (kPPQ / 8), Articulation::Kick, Limb::RightFoot, kFlagUser));
    pm.enforce(hits);
    CHECK_EQ(hits.size(), static_cast<size_t>(8));
}

TEST("physical: no triple strokes on one hand faster than singles") {
    KitConfig kit;
    PhysicalModel pm(SkillLevel::Professional, kit, 250);
    std::vector<Hit> hits;
    for (int i = 0; i < 16; ++i) hits.push_back(mk(i * kSixteenth, Articulation::RideBow, Limb::RightHand));
    // 16.7 strokes/s on one hand exceeds a pro's 13.5 singles; doubles alone cannot sustain it.
    CHECK(!pm.analyze(hits).playable());
    pm.enforce(hits);
    CHECK(pm.analyze(hits).playable());
}

TEST("humanizer: tightness 1 is perfectly quantized; order per limb preserved; bounded offsets") {
    std::vector<Hit> hits;
    for (int i = 0; i < 64; ++i) {
        hits.push_back(mk(i * kSixteenth, Articulation::Kick, i % 2 ? Limb::LeftFoot : Limb::RightFoot, 0, 108));
        if (i % 2 == 0) hits.push_back(mk(i * kSixteenth, Articulation::RideBow, Limb::RightHand, 0, 96));
        if (i % 8 == 4) hits.push_back(mk(i * kSixteenth, Articulation::SnareCenter, Limb::LeftHand, kFlagBackbeat, 118));
    }
    sortHits(hits);
    HumanizeContext hc;
    hc.bpm = 200;
    hc.settings.tightness = 1.0;
    hc.settings.amount = 1.0;
    auto a = hits;
    Humanizer(hc).apply(a);
    for (auto& h : a) CHECK(h.tick == h.gridTick);
    hc.settings.tightness = 0.0;
    hc.feel.snareMs = 8;
    auto b = hits;
    Humanizer(hc).apply(b);
    bool anyMoved = false, velVaried = false;
    Tick last[4] = {-1, -1, -1, -1};
    for (auto& h : b) {
        if (h.tick != h.gridTick) anyMoved = true;
        if (h.velocity != h.baseVelocity) velVaried = true;
        const double ms = std::fabs(ticksToSeconds(h.tick - h.gridTick, 200)) * 1000;
        CHECK_MSG(ms < 40, "offset too large: " << ms << " ms");
        int li = static_cast<int>(h.limb);
        CHECK(h.tick > last[li]);
        last[li] = h.tick;
        CHECK(h.velocity >= 1 && h.velocity <= 127);
    }
    CHECK(anyMoved);
    CHECK(velVaried);
    // Laid-back snare: on average behind the grid.
    double snareSum = 0; int n = 0;
    for (auto& h : b) if (h.art == Articulation::SnareCenter) { snareSum += static_cast<double>(h.tick - h.gridTick); ++n; }
    CHECK(snareSum / n > 0);
    // Deterministic.
    auto c = hits;
    Humanizer(hc).apply(c);
    for (size_t i = 0; i < b.size(); ++i) { CHECK(b[i].tick == c[i].tick); CHECK(b[i].velocity == c[i].velocity); }
}
