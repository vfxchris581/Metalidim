#pragma once
// Genre knowledge: tempos, preferred grooves per section, blast/kick/fill vocabulary and feel.
#include <array>
#include <vector>

#include "metalidim/Params.h"

namespace mdm {

struct SectionTemplate {
    SectionType type;
    int bars;
};

struct GenreProfile {
    Genre genre;
    double bpmMin, bpmMax, bpmDefault;
    TimeSignature defaultTimeSig;
    std::array<double, kGrooveStyleCount> grooveWeights{};  // base vocabulary
    std::array<double, kBlastStyleCount> blastWeights{};
    std::array<double, kKickPatternCount> kickWeights{};   // used for double-bass sections
    std::array<double, kFillStyleCount> fillWeights{};
    std::array<double, 8> cymbalWeights{};                  // indexed by CymbalVoice
    double ghostTendency;        // how much ghost-note vocabulary the style uses
    double kickConsistency;      // 1 = machine-flat metal kicks, 0 = very dynamic
    double snareLayBackMs;       // feel: positive = snare behind the beat
    double cymbalPushMs;         // feel: positive = cymbals ahead of the beat
    double tomFillBias;          // preference for toms over snare in fills
    std::vector<SectionTemplate> form;  // typical song form
};

const GenreProfile& genreProfile(Genre g);

// Groove weights for a section type in a genre (base vocabulary × section character).
std::array<double, kGrooveStyleCount> sectionGrooveWeights(Genre g, SectionType t, const PerformanceControls& c);

}  // namespace mdm
