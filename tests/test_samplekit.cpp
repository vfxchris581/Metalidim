#include "TestFramework.h"
#include "metalidim/SampleKit.h"

using namespace mdm;

namespace {
Articulation art(const char* name) {
    auto g = guessSample(name);
    if (!g) throw mt::Failure{std::string("no guess for ") + name};
    return g->art;
}
}  // namespace

TEST("sample kit: file names map to the right articulation") {
    CHECK(art("Kick_01.wav") == Articulation::Kick);
    CHECK(art("BD hard.wav") == Articulation::Kick);
    CHECK(art("Bass Drum In.wav") == Articulation::Kick);
    CHECK(art("Snare_Center_v3.wav") == Articulation::SnareCenter);
    CHECK(art("snare-rimshot-02.wav") == Articulation::SnareRimshot);
    CHECK(art("SN_Rim_rr1.wav") == Articulation::SnareRimshot);
    CHECK(art("Snare Sidestick.aif") == Articulation::SnareSidestick);
    CHECK(art("SnareGhost.wav") == Articulation::SnareGhost);
    CHECK(art("HiHatOpen.wav") == Articulation::HiHatOpen);
    CHECK(art("FloorTom2.wav") == Articulation::FloorTom2);
    CHECK(art("Snare Ghost 1.wav") == Articulation::SnareGhost);
    CHECK(art("HH Closed.wav") == Articulation::HiHatClosed);
    CHECK(art("Hi Hat Open 3.wav") == Articulation::HiHatOpen);
    CHECK(art("HiHat_Pedal.wav") == Articulation::HiHatPedal);
    CHECK(art("hihat foot splash.wav") == Articulation::HiHatPedalSplash);
    CHECK(art("HH Tight.wav") == Articulation::HiHatTight);
    CHECK(art("Ride Bell.wav") == Articulation::RideBell);
    CHECK(art("Ride_Bow_v2.wav") == Articulation::RideBow);
    CHECK(art("Ride Edge.wav") == Articulation::RideEdge);
    CHECK(art("Crash 1.wav") == Articulation::Crash1);
    CHECK(art("Crash2_hard.wav") == Articulation::Crash2);
    CHECK(art("Crash Right.wav") == Articulation::Crash2);
    CHECK(art("Crash 1 Choke.wav") == Articulation::Crash1Choke);
    CHECK(art("China 18.wav") == Articulation::China);
    CHECK(art("Splash 10.wav") == Articulation::Splash);
    CHECK(art("Stack.wav") == Articulation::Stack);
    CHECK(art("Tom1.wav") == Articulation::Tom1);
    CHECK(art("Rack Tom 2.wav") == Articulation::Tom2);
    CHECK(art("Tom 3 v4.wav") == Articulation::Tom3);
    CHECK(art("Tom 4.wav") == Articulation::FloorTom1);
    CHECK(art("Floor Tom 2.wav") == Articulation::FloorTom2);
    CHECK(art("FT1_soft.wav") == Articulation::FloorTom1);
    CHECK(art("High Tom.wav") == Articulation::Tom1);
    CHECK(art("Low Tom.wav") == Articulation::Tom3);
    // The parent folder name counts too.
    CHECK(art("Kit/Snare/Hit_04.wav") == Articulation::SnareCenter);
    CHECK(art("C:\\Samples\\Toms\\Floor\\hit.wav") == Articulation::FloorTom1);
    CHECK(!guessSample("Vocal chop.wav").has_value());
}

TEST("sample kit: velocity layers and round robins from names") {
    auto g = guessSample("Snare_Center_v3_rr2.wav");
    CHECK(g && g->velocityKey == 3 && g->roundRobin == 2);
    auto h = guessSample("Kick hard 04.wav");
    CHECK(h && h->velocityKey == 7 && h->roundRobin == 4);
    auto i = guessSample("Tom 2 vel 5.wav");
    CHECK(i && i->art == Articulation::Tom2 && i->velocityKey == 5 && i->roundRobin == -1);
    auto j = guessSample("Crash 2.wav");
    CHECK(j && j->roundRobin == -1);  // the 2 is the crash number, not a variation
}

TEST("sample kit: auto-mapping a folder builds layers and round robins") {
    std::vector<std::string> files = {
        "/kit/Kick_v1_rr1.wav", "/kit/Kick_v1_rr2.wav", "/kit/Kick_v2_rr1.wav", "/kit/Kick_v2_rr2.wav", "/kit/Kick_v3.wav",
        "/kit/Snare_01.wav", "/kit/Snare_02.wav", "/kit/Snare_03.wav", "/kit/readme.txt", "/kit/Fx Riser.wav",
        "/kit/HH Closed.wav", "/kit/HH Open.wav", "/kit/Ride.wav", "/kit/Ride Bell.wav"};
    auto r = autoMapSamples(files, "Test Kit");
    CHECK_EQ(r.mapped, 12);
    CHECK_EQ(r.unmatched.size(), static_cast<size_t>(1));  // the riser; readme is not audio
    const auto& kick = r.kit[Articulation::Kick];
    CHECK_EQ(kick.layers.size(), static_cast<size_t>(3));
    CHECK_EQ(kick.layers[0].velLo, 1);
    CHECK_EQ(kick.layers[2].velHi, 127);
    CHECK(kick.layers[0].velHi + 1 == kick.layers[1].velLo);
    CHECK_EQ(kick.layers[0].files.size(), static_cast<size_t>(2));
    const auto& sn = r.kit[Articulation::SnareCenter];
    CHECK_EQ(sn.layers.size(), static_cast<size_t>(1));
    CHECK_EQ(sn.layers[0].files.size(), static_cast<size_t>(3));
    CHECK_EQ(r.kit.sampleCount(), 12);
    // Missing articulations fall back like drum maps.
    CHECK(r.kit.resolve(Articulation::SnareGhost) == Articulation::SnareCenter);
    CHECK(r.kit.resolve(Articulation::HiHatTight) == Articulation::HiHatClosed);
    CHECK(r.kit.resolve(Articulation::Tom1) == Articulation::Count);
}

TEST("sample kit: JSON round trip with relative paths") {
    SampleKitDef k;
    k.name = "Studio";
    k[Articulation::Kick].layers.push_back({1, 64, {"/home/me/kit/kick soft.wav"}});
    k[Articulation::Kick].layers.push_back({65, 127, {"/home/me/kit/kick hard.wav", "/other/kick.wav"}});
    k[Articulation::Kick].gainDb = -3;
    k[Articulation::Kick].tune = 1.5;
    Json j = k.toJson("/home/me/kit");
    CHECK(j["slots"]["kick"]["layers"].items()[0]["files"].items()[0].string() == "kick soft.wav");
    CHECK(j["slots"]["kick"]["layers"].items()[1]["files"].items()[1].string() == "/other/kick.wav");
    auto r = SampleKitDef::fromJson(Json::parse(j.dump()), "/moved/kit");
    CHECK(r.name == "Studio");
    CHECK(r[Articulation::Kick].layers[0].files[0] == "/moved/kit/kick soft.wav");
    CHECK(r[Articulation::Kick].layers[1].files[1] == "/other/kick.wav");
    CHECK(r[Articulation::Kick].gainDb == -3);
    CHECK(r[Articulation::Kick].tune == 1.5);
    CHECK_THROWS(SampleKitDef::fromJson(Json::parse("{}")));
}
