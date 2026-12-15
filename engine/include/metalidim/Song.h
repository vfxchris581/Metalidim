#pragma once
// Song model and the high-level generation API.
#include <string>
#include <vector>

#include "metalidim/Humanizer.h"
#include "metalidim/Params.h"
#include "metalidim/Performance.h"

namespace mdm {

struct Section {
    uint64_t id = 0;
    SectionType type = SectionType::Verse;
    std::string name;            // optional user label
    int bars = 8;
    SectionParams params;
    uint64_t seed = 1;
    bool hasBpm = false;         // per-section tempo override
    double bpm = 0;
    bool hasTimeSig = false;     // per-section meter override
    TimeSignature timeSig;
    bool locked = false;         // "generate all" leaves locked sections untouched
    uint64_t humanizeSalt = 0;
    double humanizeBoost = 0;    // 0..1, added looseness for "make more human"   // bumped by "make more human" to re-roll micro-timing only

    // Generated (and possibly user-edited) performance; ticks relative to the section start.
    std::vector<Hit> hits;
    bool generated = false;
    std::string summary;         // resolved style, e.g. "Blast Beat · Traditional · Ride"
    PlayabilityReport lastReport;
};

struct Song {
    std::string title = "Untitled";
    GenerationSettings settings;
    std::vector<Section> sections;
    std::string mapping = "superior3";
    uint64_t nextSectionId = 1;

    double bpmOf(size_t i) const;
    TimeSignature timeSigOf(size_t i) const;
    Tick sectionStart(size_t i) const;
    Tick sectionLength(size_t i) const;
    Tick totalLength() const;
    double durationSeconds() const;
    Section& addSection(SectionType t, int bars);
};

enum class VariationOp {
    NewVariation, Heavier, Faster, MoreTechnical, MoreDoubleBass, MoreBlasts, ChangeCymbals, MoreFills,
    MoreHuman, Simplify, Alternative
};
const char* variationOpId(VariationOp op);
bool variationOpFromId(const std::string& s, VariationOp& out);

class Generator {
public:
    // Builds a complete arrangement for the genre (target length in seconds; 0 = genre default form).
    static Song autoArrange(const GenerationSettings& settings, double targetSeconds = 0);
    // A song with a single section of the given groove.
    static Song singlePart(const GenerationSettings& settings, SectionType type, int bars, const SectionParams& params);

    static void generateAll(Song& song, bool includeLocked = false);
    static void generateSection(Song& song, size_t index);   // other sections are untouched
    static void rehumanizeSection(Song& song, size_t index); // new micro-timing/velocity only
    static void applyVariation(Song& song, size_t index, VariationOp op);

    // All hits with absolute ticks (sorted).
    static std::vector<Hit> flatten(const Song& song);
    static std::vector<Hit> flattenRange(const Song& song, size_t firstSection, size_t lastSection);

    static HumanizeContext humanizeContextFor(const Song& song, size_t index);
};

}  // namespace mdm
