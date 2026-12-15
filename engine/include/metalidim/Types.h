#pragma once
// Metalidim — core types shared by every part of the engine.
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace mdm {

using Tick = int64_t;
constexpr int kPPQ = 960;                 // ticks per quarter note
constexpr int kSixteenth = kPPQ / 4;      // 240
constexpr int kEighth = kPPQ / 2;         // 480

// Every distinct sound the generator can ask a drum library for.
enum class Articulation : uint8_t {
    Kick,
    SnareCenter,
    SnareRimshot,
    SnareSidestick,
    SnareGhost,
    HiHatClosed,
    HiHatTight,
    HiHatOpen,
    HiHatPedal,
    HiHatPedalSplash,
    RideBow,
    RideBell,
    RideEdge,
    Crash1,
    Crash2,
    Crash1Choke,
    Crash2Choke,
    China,
    Splash,
    Stack,
    Tom1,
    Tom2,
    Tom3,
    FloorTom1,
    FloorTom2,
    Count
};
constexpr int kArticulationCount = static_cast<int>(Articulation::Count);

const char* articulationId(Articulation a);    // stable id used in files, e.g. "snare_rimshot"
const char* articulationName(Articulation a);  // display name, e.g. "Snare Rimshot"
bool articulationFromId(const std::string& id, Articulation& out);

// Physical instrument an articulation is played on.
enum class KitPiece : uint8_t {
    Kick, Snare, HiHat, Ride, CrashL, CrashR, China, Splash, Stack,
    Tom1, Tom2, Tom3, FloorTom1, FloorTom2, Count
};
KitPiece pieceOf(Articulation a);
const char* pieceName(KitPiece p);

// Track groups used for split MIDI export.
enum class TrackGroup : uint8_t { Kick, Snare, HiHat, Cymbals, Toms, Count };
TrackGroup groupOf(Articulation a);
const char* groupName(TrackGroup g);

bool isCymbal(Articulation a);
bool isTom(Articulation a);
bool isHandPlayed(Articulation a);

enum class Limb : uint8_t { RightHand, LeftHand, RightFoot, LeftFoot, None };
const char* limbName(Limb l);
inline bool isHand(Limb l) { return l == Limb::RightHand || l == Limb::LeftHand; }
inline bool isFoot(Limb l) { return l == Limb::RightFoot || l == Limb::LeftFoot; }

// Hit flags describe musical role; the humanizer and validator read them.
enum HitFlag : uint16_t {
    kFlagNone = 0,
    kFlagAccent = 1 << 0,
    kFlagGhost = 1 << 1,
    kFlagGrace = 1 << 2,       // flam / drag grace note
    kFlagFill = 1 << 3,
    kFlagBackbeat = 1 << 4,
    kFlagDownbeat = 1 << 5,
    kFlagDouble = 1 << 6,      // second stroke of a double stroke
    kFlagGravity = 1 << 7,     // gravity-roll stroke (one-handed pivot technique)
    kFlagTransition = 1 << 8,  // section-change crash/landing
    kFlagEnding = 1 << 9,
    kFlagUser = 1 << 10,       // placed or edited by the user — never auto-removed
};

struct Hit {
    Tick tick = 0;             // humanized position (what is exported)
    Tick gridTick = 0;         // musical position before humanization
    Articulation art = Articulation::Kick;
    uint8_t velocity = 100;    // final (humanized) velocity
    uint8_t baseVelocity = 100;  // musical intent before humanization
    Limb limb = Limb::None;
    uint16_t flags = kFlagNone;
    int length = 120;          // note length in ticks
    bool has(HitFlag f) const { return (flags & f) != 0; }
};

struct TimeSignature {
    int num = 4;
    int den = 4;
    bool operator==(const TimeSignature& o) const { return num == o.num && den == o.den; }
    Tick ticksPerBar() const { return static_cast<Tick>(num) * kPPQ * 4 / den; }
    Tick ticksPerBeatUnit() const { return static_cast<Tick>(kPPQ) * 4 / den; }
    bool isCompound() const { return den == 8 && num % 3 == 0 && num >= 6; }
};

enum class SkillLevel : uint8_t { Intermediate, Advanced, Professional, ExtremeTechnical };
const char* skillName(SkillLevel s);

// Physical capability of a drummer at a given skill level.
struct SkillLimits {
    double handSinglesPerSec;  // max single strokes per second, one hand
    double handDoublesFactor;  // doubles allow this multiple of the single-stroke rate
    double footPerSec;         // max strokes per second, one foot
    double gravityPerSec;      // one-handed gravity roll rate
    double timingSdMs;         // natural timing spread (ms) at tightness 0
    double velocitySd;         // natural velocity spread at humanize 1
};
SkillLimits limitsFor(SkillLevel s);

struct KitConfig {
    int rackToms = 3;          // 1..3
    int floorToms = 2;         // 0..2
    bool doublePedal = true;
    bool hasChina = true;
    bool hasSplash = true;
    bool hasStack = true;
    bool hasSecondCrash = true;
    bool hiHatClutch = false;  // drop clutch keeps hats closed while the left foot plays kick
    std::vector<Articulation> toms() const;  // high → low
};

double ticksToSeconds(Tick t, double bpm);
Tick secondsToTicks(double s, double bpm);

}  // namespace mdm
