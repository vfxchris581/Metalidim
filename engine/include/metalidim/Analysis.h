#pragma once
// Performance analysis of hits or MIDI files: statistics plus a playability check with
// inferred sticking/footing. Used by the test-suite, the CLI "analyze" command and the UI.
#include <array>
#include <string>
#include <vector>

#include "metalidim/DrumMap.h"
#include "metalidim/Midi.h"
#include "metalidim/Performance.h"

namespace mdm {

struct GroupStats {
    int count = 0;
    int velMin = 127, velMax = 0;
    double velMean = 0;
    double timingSpreadMs = 0;   // RMS offset from the grid (when grid positions are known)
};

struct PerformanceAnalysis {
    int totalNotes = 0;
    std::array<int, kArticulationCount> perArticulation{};
    std::array<GroupStats, static_cast<size_t>(TrackGroup::Count)> groups{};
    double maxKickRatePerFoot = 0;   // strokes/s
    double maxHandRate = 0;          // strokes/s
    int distinctVelocitiesKick = 0;
    PlayabilityReport playability;
    std::string text() const;
};

// Infer limbs for hits without limb information (imported MIDI).
void inferLimbs(std::vector<Hit>& hits, double bpm, SkillLevel skill, bool doublePedal);

PerformanceAnalysis analyzeHits(const std::vector<Hit>& hits, double bpm, SkillLevel skill, const KitConfig& kit);
PerformanceAnalysis analyzeMidi(const MidiFileInfo& info, const DrumMap& map, SkillLevel skill, const KitConfig& kit);

}  // namespace mdm

namespace mdm {
// Plain-text drum tab of grid positions (one row per articulation in use).
// stepTicks: column resolution (kSixteenth, kPPQ/8, kPPQ/6, ...); 0 = choose automatically.
std::string asciiTab(const std::vector<Hit>& hits, TimeSignature ts, int firstBar, int bars, Tick stepTicks = 0);
}  // namespace mdm
