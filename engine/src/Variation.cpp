// Section variation operations. Each one edits only the chosen section's parameters, then
// regenerates that section; the rest of the arrangement is preserved exactly.
#include <algorithm>
#include <cmath>

#include "Patterns.h"
#include "metalidim/Meter.h"
#include "metalidim/Song.h"

namespace mdm {

namespace {
const char* const kOpIds[] = {"variation", "heavier", "faster", "technical", "more_double_bass", "more_blasts",
                              "change_cymbals", "more_fills", "more_human", "simplify", "alternative"};

void up(double& v, double d) { v = std::clamp(v + d, 0.0, 1.0); }

// Freeze the currently resolved style into the section parameters so a variation changes
// only what it is meant to change.
void pin(Song& song, size_t i) {
    Section& s = song.sections[i];
    detail::SectionStyle st = detail::resolveSectionStyle(song, i);
    if (s.params.groove == GrooveStyle::Auto) s.params.groove = st.groove;
    if (s.params.blast == BlastStyle::Auto) s.params.blast = st.blast;
    if (s.params.kick == KickPattern::Auto) s.params.kick = st.kick;
    if (s.params.cymbal == CymbalVoice::Auto) s.params.cymbal = st.cymbal;
    if (!s.params.hasControls) { s.params.controls = song.settings.controls; s.params.hasControls = true; }
}
}  // namespace

const char* variationOpId(VariationOp op) { return kOpIds[static_cast<int>(op)]; }
bool variationOpFromId(const std::string& str, VariationOp& out) {
    for (int i = 0; i < 11; ++i) if (str == kOpIds[i]) { out = static_cast<VariationOp>(i); return true; }
    return false;
}

void Generator::applyVariation(Song& song, size_t i, VariationOp op) {
    if (i >= song.sections.size()) return;
    Section& s = song.sections[i];
    Rng rng(hashCombine(s.seed, static_cast<uint64_t>(op) * 131 + s.id));
    auto& p = s.params;
    using GS = GrooveStyle;
    switch (op) {
        case VariationOp::NewVariation:
            s.seed = hashCombine(s.seed, 0x5641524Eull);
            break;
        case VariationOp::Heavier:
            pin(song, i);
            up(p.controls.intensity, 0.15);
            up(p.controls.doubleBass, 0.1);
            if (p.groove == GS::StraightBeat || p.groove == GS::DoubleTime) p.groove = GS::HalfTime;
            else if (p.groove == GS::HalfTime) p.groove = GS::Breakdown;
            if (p.cymbal == CymbalVoice::HiHatClosed || p.cymbal == CymbalVoice::HiHatOpen)
                p.cymbal = song.settings.kit.hasChina ? CymbalVoice::China : CymbalVoice::Crash;
            break;
        case VariationOp::Faster:
            pin(song, i);
            if (p.groove == GS::HalfTime || p.groove == GS::Doom || p.groove == GS::Breakdown) p.groove = GS::StraightBeat;
            else if (p.groove == GS::StraightBeat) p.groove = GS::DoubleTime;
            else if (p.groove == GS::DoubleTime) p.groove = GS::ThrashSkank;
            if (p.kick == KickPattern::Alternating8 || p.kick == KickPattern::Groove || p.kick == KickPattern::Gallop) p.kick = KickPattern::Straight16;
            else if (p.kick == KickPattern::Straight16) p.kick = KickPattern::Triplet16;
            else if (p.kick == KickPattern::Triplet16) p.kick = KickPattern::Straight32;
            p.cymbalRate = std::min(4, std::max(1, p.cymbalRate) * 2);
            up(p.controls.blast, 0.2);
            if (p.groove == GS::Blast) {
                // Denser blast types: hammer → traditional → bomb → hyper.
                if (p.blast == BlastStyle::Hammer) p.blast = BlastStyle::Traditional;
                else if (p.blast == BlastStyle::Traditional || p.blast == BlastStyle::Alternate ||
                         p.blast == BlastStyle::KickSnareAlternating) p.blast = BlastStyle::Bomb;
                else if (p.blast == BlastStyle::Bomb || p.blast == BlastStyle::SnareLed) p.blast = BlastStyle::Hyper;
            }
            break;
        case VariationOp::MoreTechnical:
            pin(song, i);
            up(p.controls.technicalDifficulty, 0.2);
            up(p.controls.grooveComplexity, 0.2);
            up(p.controls.fillComplexity, 0.2);
            up(p.controls.snareComplexity, 0.15);
            if (p.groove == GS::DoubleBass || p.groove == GS::Gallop)
                p.kick = rng.chance(0.5) ? KickPattern::VariableSpeed : KickPattern::Bursts;
            if (p.groove == GS::Blast) p.blast = BlastStyle::Technical;
            if (p.groove == GS::StraightBeat || p.groove == GS::HalfTime) p.groove = rng.chance(0.5) ? GS::Polyrhythm : GS::Djent;
            s.seed = hashCombine(s.seed, 0x54454348ull);
            break;
        case VariationOp::MoreDoubleBass:
            pin(song, i);
            up(p.controls.doubleBass, 0.25);
            if (p.groove != GS::DoubleBass && p.groove != GS::Blast && p.groove != GS::Gallop) {
                p.groove = GS::DoubleBass;
                if (p.kick == KickPattern::Groove || p.kick == KickPattern::Alternating8) p.kick = KickPattern::Straight16;
            } else if (p.groove == GS::Gallop) {
                p.groove = GS::DoubleBass; p.kick = KickPattern::Straight16;
            } else if (p.groove == GS::Blast) {
                p.blast = BlastStyle::Bomb;
            }
            break;
        case VariationOp::MoreBlasts:
            pin(song, i);
            up(p.controls.blast, 0.25);
            if (p.groove == GS::Blast) {
                const BlastStyle order[] = {BlastStyle::Traditional, BlastStyle::Bomb, BlastStyle::Hammer, BlastStyle::Hyper};
                bool found = false;
                for (size_t k = 0; k < 4; ++k) if (order[k] == p.blast) { p.blast = order[(k + 1) % 4]; found = true; break; }
                if (!found) p.blast = BlastStyle::Bomb;
            } else {
                p.groove = GS::Blast;
            }
            if (p.cymbal == CymbalVoice::HiHatClosed) p.cymbal = CymbalVoice::Ride;
            break;
        case VariationOp::ChangeCymbals: {
            pin(song, i);
            std::vector<CymbalVoice> opts = {CymbalVoice::HiHatClosed, CymbalVoice::HiHatOpen, CymbalVoice::Ride,
                                             CymbalVoice::RideBell, CymbalVoice::China, CymbalVoice::Crash, CymbalVoice::Stack};
            opts.erase(std::remove(opts.begin(), opts.end(), p.cymbal), opts.end());
            p.cymbal = rng.pick(opts);
            p.cymbalRate = rng.pick(std::vector<int>{0, 1, 2});
            up(p.controls.cymbalActivity, 0.1);
            break;
        }
        case VariationOp::MoreFills:
            pin(song, i);
            up(p.controls.fillFrequency, 0.3);
            up(p.controls.fillLength, 0.25);
            up(p.controls.fillIntensity, 0.1);
            p.fillAtEnd = true;
            {
                // A longer transition fill (in felt beats), up to a full bar.
                const int pulses = static_cast<int>(Meter(song.timeSigOf(i)).pulses().size());
                p.fillPulses = std::min(pulses, std::max(p.fillPulses + 1, 2 + static_cast<int>(std::lround(p.controls.fillLength * 2))));
            }
            break;
        case VariationOp::MoreHuman:
            s.humanizeBoost = std::min(1.0, s.humanizeBoost + 0.25);
            s.humanizeSalt++;
            rehumanizeSection(song, i);
            return;
        case VariationOp::Simplify:
            pin(song, i);
            up(p.controls.grooveComplexity, -0.25);
            up(p.controls.technicalDifficulty, -0.25);
            up(p.controls.snareComplexity, -0.25);
            up(p.controls.fillComplexity, -0.25);
            up(p.controls.fillFrequency, -0.2);
            if (p.groove == GS::Blast) p.groove = GS::DoubleBass;
            else if (p.groove == GS::Polyrhythm || p.groove == GS::Djent) p.groove = GS::HalfTime;
            if (p.kick == KickPattern::VariableSpeed || p.kick == KickPattern::Straight32 || p.kick == KickPattern::Triplet32 ||
                p.kick == KickPattern::Bursts)
                p.kick = KickPattern::Straight16;
            if (p.blast == BlastStyle::Technical || p.blast == BlastStyle::Hyper || p.blast == BlastStyle::Gravity)
                p.blast = BlastStyle::Traditional;
            break;
        case VariationOp::Alternative:
            p = SectionParams{};
            s.seed = hashCombine(s.seed, rng.next());
            break;
    }
    generateSection(song, i);
}

}  // namespace mdm
