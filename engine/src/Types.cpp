#include "metalidim/Types.h"

#include <cmath>

namespace mdm {

namespace {
struct ArtInfo {
    const char* id;
    const char* name;
    KitPiece piece;
    TrackGroup group;
};
const ArtInfo kArt[kArticulationCount] = {
    {"kick", "Kick", KitPiece::Kick, TrackGroup::Kick},
    {"snare_center", "Snare Center", KitPiece::Snare, TrackGroup::Snare},
    {"snare_rimshot", "Snare Rimshot", KitPiece::Snare, TrackGroup::Snare},
    {"snare_sidestick", "Snare Sidestick", KitPiece::Snare, TrackGroup::Snare},
    {"snare_ghost", "Snare Ghost", KitPiece::Snare, TrackGroup::Snare},
    {"hihat_closed", "Hi-Hat Closed", KitPiece::HiHat, TrackGroup::HiHat},
    {"hihat_tight", "Hi-Hat Tight", KitPiece::HiHat, TrackGroup::HiHat},
    {"hihat_open", "Hi-Hat Open", KitPiece::HiHat, TrackGroup::HiHat},
    {"hihat_pedal", "Hi-Hat Pedal", KitPiece::HiHat, TrackGroup::HiHat},
    {"hihat_pedal_splash", "Hi-Hat Pedal Splash", KitPiece::HiHat, TrackGroup::HiHat},
    {"ride_bow", "Ride Bow", KitPiece::Ride, TrackGroup::Cymbals},
    {"ride_bell", "Ride Bell", KitPiece::Ride, TrackGroup::Cymbals},
    {"ride_edge", "Ride Edge", KitPiece::Ride, TrackGroup::Cymbals},
    {"crash1", "Crash 1", KitPiece::CrashL, TrackGroup::Cymbals},
    {"crash2", "Crash 2", KitPiece::CrashR, TrackGroup::Cymbals},
    {"crash1_choke", "Crash 1 Choke", KitPiece::CrashL, TrackGroup::Cymbals},
    {"crash2_choke", "Crash 2 Choke", KitPiece::CrashR, TrackGroup::Cymbals},
    {"china", "China", KitPiece::China, TrackGroup::Cymbals},
    {"splash", "Splash", KitPiece::Splash, TrackGroup::Cymbals},
    {"stack", "Stack", KitPiece::Stack, TrackGroup::Cymbals},
    {"tom1", "Rack Tom 1", KitPiece::Tom1, TrackGroup::Toms},
    {"tom2", "Rack Tom 2", KitPiece::Tom2, TrackGroup::Toms},
    {"tom3", "Rack Tom 3", KitPiece::Tom3, TrackGroup::Toms},
    {"floor_tom1", "Floor Tom 1", KitPiece::FloorTom1, TrackGroup::Toms},
    {"floor_tom2", "Floor Tom 2", KitPiece::FloorTom2, TrackGroup::Toms},
};
}  // namespace

const char* articulationId(Articulation a) { return kArt[static_cast<int>(a)].id; }
const char* articulationName(Articulation a) { return kArt[static_cast<int>(a)].name; }
bool articulationFromId(const std::string& id, Articulation& out) {
    for (int i = 0; i < kArticulationCount; ++i)
        if (id == kArt[i].id) { out = static_cast<Articulation>(i); return true; }
    return false;
}
KitPiece pieceOf(Articulation a) { return kArt[static_cast<int>(a)].piece; }
TrackGroup groupOf(Articulation a) { return kArt[static_cast<int>(a)].group; }

const char* pieceName(KitPiece p) {
    static const char* n[] = {"Kick", "Snare", "Hi-Hat", "Ride", "Crash L", "Crash R", "China", "Splash",
                              "Stack", "Tom 1", "Tom 2", "Tom 3", "Floor Tom 1", "Floor Tom 2"};
    return n[static_cast<int>(p)];
}
const char* groupName(TrackGroup g) {
    static const char* n[] = {"Kick", "Snare", "Hi-Hat", "Cymbals", "Toms"};
    return n[static_cast<int>(g)];
}
const char* limbName(Limb l) {
    static const char* n[] = {"RH", "LH", "RF", "LF", "-"};
    return n[static_cast<int>(l)];
}
const char* skillName(SkillLevel s) {
    static const char* n[] = {"Intermediate", "Advanced", "Professional", "Extreme Technical"};
    return n[static_cast<int>(s)];
}

bool isCymbal(Articulation a) {
    auto g = groupOf(a);
    return g == TrackGroup::Cymbals || g == TrackGroup::HiHat;
}
bool isTom(Articulation a) { return groupOf(a) == TrackGroup::Toms; }
bool isHandPlayed(Articulation a) {
    return a != Articulation::Kick && a != Articulation::HiHatPedal && a != Articulation::HiHatPedalSplash;
}

SkillLimits limitsFor(SkillLevel s) {
    // Rates are strokes per second per limb. Reference points: 16th-note double bass at
    // 200 BPM is 6.7 strokes/s per foot; at 250 BPM it is 8.3/s.
    switch (s) {
        case SkillLevel::Intermediate: return {9.0, 1.5, 5.6, 12.0, 9.0, 9.0};
        case SkillLevel::Advanced: return {11.0, 1.6, 7.0, 16.0, 7.0, 7.5};
        case SkillLevel::Professional: return {13.5, 1.7, 8.6, 20.0, 5.0, 6.0};
        case SkillLevel::ExtremeTechnical: return {16.5, 1.8, 10.2, 24.0, 3.8, 5.0};
    }
    return {11.0, 1.6, 7.0, 16.0, 7.0, 7.5};
}

std::vector<Articulation> KitConfig::toms() const {
    std::vector<Articulation> t;
    const Articulation racks[] = {Articulation::Tom1, Articulation::Tom2, Articulation::Tom3};
    const Articulation floors[] = {Articulation::FloorTom1, Articulation::FloorTom2};
    for (int i = 0; i < rackToms && i < 3; ++i) t.push_back(racks[i]);
    for (int i = 0; i < floorToms && i < 2; ++i) t.push_back(floors[i]);
    if (t.empty()) t.push_back(Articulation::FloorTom1);
    return t;
}

double ticksToSeconds(Tick t, double bpm) { return static_cast<double>(t) / kPPQ * 60.0 / bpm; }
Tick secondsToTicks(double s, double bpm) { return static_cast<Tick>(std::llround(s * bpm / 60.0 * kPPQ)); }

}  // namespace mdm
