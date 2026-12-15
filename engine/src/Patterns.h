#pragma once
// Internal: shared context for the pattern renderers (groove, double bass, blast, fill).
#include <vector>

#include "metalidim/Genre.h"
#include "metalidim/Meter.h"
#include "metalidim/Random.h"
#include "metalidim/Types.h"

namespace mdm {
namespace detail {

// A riff-locked rhythmic motif on a 16th-note grid (what the guitars "chug").
struct Motif {
    int steps = 16;                 // length in 16ths
    std::vector<uint8_t> cells;     // 0 = rest, 1 = hit, 2 = accented hit
    uint8_t at(int step) const { return cells.empty() ? 0 : cells[static_cast<size_t>(((step % steps) + steps) % steps)]; }
};

// Choices made once per section so that every bar of a part belongs together.
struct SectionStyle {
    GrooveStyle groove = GrooveStyle::StraightBeat;
    BlastStyle blast = BlastStyle::Traditional;
    KickPattern kick = KickPattern::Groove;
    CymbalVoice cymbal = CymbalVoice::HiHatClosed;
    int cymbalRate = 2;                         // hits per quarter note
    FillStyle fill = FillStyle::Auto;
    Articulation backbeat = Articulation::SnareCenter;
    Articulation crashA = Articulation::Crash1;
    Articulation crashB = Articulation::Crash2;
    bool djentHalfTime = true;
    int polyGroup = 3;                          // grouping (in 16ths) for polyrhythmic cymbals
    Motif motif;
    int ghostDensity = 0;                       // 0..3
    bool openHatPickups = false;
    bool rideBellAccents = false;
};

struct BarContext {
    const Meter* meter = nullptr;
    Tick barStart = 0;                          // relative to the section start
    int barIndex = 0;
    int barsInSection = 1;
    int globalStep0 = 0;                        // 16th-step index of the bar start (for motif phase)
    double bpm = 120;
    SkillLevel skill = SkillLevel::Professional;
    SkillLimits limits{};
    const KitConfig* kit = nullptr;
    const GenreProfile* profile = nullptr;
    PerformanceControls ctl;
    HumanizeSettings hum;
    SectionType sectionType = SectionType::Verse;
    SectionStyle* style = nullptr;
    Limb* nextFoot = nullptr;                   // alternation state that carries across bars
    bool leadRight = true;
    int variation = 0;                          // 0 = main bar, 1..3 increasing phrase variation

    Tick barEnd() const { return barStart + meter->barTicks(); }
    double stepRate(Tick step) const { return 1.0 / ticksToSeconds(step, bpm); }
    // Can `limbs` limbs alternating play a continuous stream at this step size?
    bool feasible(Tick step, int limbs, double perLimbRate) const { return stepRate(step) / limbs <= perLimbRate * 1.0001; }
    bool hasKitPiece(Articulation a) const;
    Limb takeFoot();                            // returns the next foot in alternation
    Limb leadFoot() const { return leadRight ? Limb::RightFoot : Limb::LeftFoot; }
};

class Sink {
public:
    explicit Sink(std::vector<Hit>& out) : out_(out) {}
    Hit& add(Tick t, Articulation a, int vel, Limb l, uint16_t flags = kFlagNone);
    std::vector<Hit>& hits() { return out_; }
private:
    std::vector<Hit>& out_;
};

// Fallback for kit pieces the configured kit does not have.
Articulation substitute(const BarContext& c, Articulation a);
Articulation cymbalArticulation(const BarContext& c, CymbalVoice v);

Motif makeMotif(GrooveStyle g, const Meter& m, Rng& rng, double complexity, double density);

// Renderers. Each writes hits in [from, to) relative to the section start.
void renderGroove(BarContext& c, Tick from, Tick to, Rng& rng, Sink& s);
void renderKickPattern(BarContext& c, KickPattern k, Tick from, Tick to, Rng& rng, Sink& s, int baseVel);
void renderBlast(BarContext& c, BlastStyle b, Tick from, Tick to, Rng& rng, Sink& s);
void renderCymbalLine(BarContext& c, CymbalVoice v, int perQuarter, Tick from, Tick to, Rng& rng, Sink& s);
void renderFill(BarContext& c, FillStyle f, Tick from, Tick to, Rng& rng, Sink& s, bool endsSong);
KickPattern feasibleKick(const BarContext& c, KickPattern k);

}  // namespace detail
struct Song;
namespace detail {
SectionStyle resolveSectionStyle(const Song& song, size_t index);

}  // namespace detail
}  // namespace mdm
