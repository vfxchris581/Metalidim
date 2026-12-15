#pragma once
// Sample kits: which audio files play for each articulation, with velocity layers and
// round robins, plus per-drum mix settings. Also automatic mapping of a folder of samples
// by file name ("Snare_Rim_v3_rr2.wav" → snare rimshot, velocity layer 3, round robin 2).
#include <array>
#include <optional>
#include <string>
#include <vector>

#include "metalidim/Json.h"
#include "metalidim/Types.h"

namespace mdm {

struct SampleLayer {
    int velLo = 1;                    // inclusive velocity range
    int velHi = 127;
    std::vector<std::string> files;   // round robins (played in rotation, never the same twice in a row)
};

struct KitSlot {
    std::vector<SampleLayer> layers;  // sorted by velLo; ranges do not overlap
    double gainDb = 0;                // -60..+12
    double pan = 0;                   // -1 (left) .. +1 (right)
    double tune = 0;                  // semitones, -12..+12
    double decay = 1;                 // 0.05..1: fraction of the sample length before a fade-out (1 = natural)
    bool empty() const;
};

struct SampleKitDef {
    std::string name = "My Kit";
    std::array<KitSlot, kArticulationCount> slots{};

    KitSlot& operator[](Articulation a) { return slots[static_cast<size_t>(a)]; }
    const KitSlot& operator[](Articulation a) const { return slots[static_cast<size_t>(a)]; }
    int sampleCount() const;
    std::vector<std::string> allFiles() const;
    // The articulation actually used for `a` (falls back like drum maps when `a` has no samples).
    Articulation resolve(Articulation a) const;

    // Paths inside the kit are stored relative to `baseDir` when they are below it.
    Json toJson(const std::string& baseDir = "") const;
    static SampleKitDef fromJson(const Json& j, const std::string& baseDir = "");
};

// What a file name says about a drum sample.
struct SampleGuess {
    Articulation art;
    int velocityKey = -1;   // ordering key for velocity layers (-1 = none given)
    int roundRobin = -1;    // round-robin index (-1 = none given)
};
std::optional<SampleGuess> guessSample(const std::string& pathOrName);

struct AutoMapResult {
    SampleKitDef kit;
    std::vector<std::string> unmatched;   // files that could not be identified
    int mapped = 0;
};
// Builds a kit from a list of files. Velocity layers are spread evenly over 1..127 in
// ascending key order; files without a velocity key in a slot become round robins of one layer.
AutoMapResult autoMapSamples(const std::vector<std::string>& files, const std::string& kitName = "Imported Kit");

bool isAudioFileName(const std::string& path);  // .wav .aif .aiff .flac

}  // namespace mdm
