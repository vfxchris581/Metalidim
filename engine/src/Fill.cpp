// Fill generator. Fills are built from real sticking cells (singles, doubles, paradiddles,
// six-stroke rolls, linear hand/foot groupings) and voiced around the kit along a contour,
// so hand motion is physically sensible: hands stay on their side and move between adjacent drums.
#include <algorithm>
#include <cmath>
#include <string>

#include "Patterns.h"

namespace mdm {
namespace detail {

namespace {

constexpr Tick k32 = kPPQ / 8;
constexpr Tick k16t = kPPQ / 6;
constexpr Tick k8t = kPPQ / 3;

struct Stroke {
    char who;        // 'R', 'L', 'K' (kick), '.' (rest)
    bool accent;
    int surface;     // index into the surface list (0 = snare)
};

std::vector<Articulation> surfacesFor(const BarContext& c) {
    std::vector<Articulation> s = {Articulation::SnareCenter};
    for (Articulation t : c.kit->toms()) s.push_back(t);
    return s;
}

FillStyle chooseStyle(const BarContext& c, Rng& rng, Tick len) {
    auto w = c.profile->fillWeights;
    auto mul = [&](FillStyle f, double m) { w[static_cast<size_t>(f)] *= m; };
    const auto& ctl = c.ctl;
    mul(FillStyle::Technical, 0.2 + 1.6 * ctl.fillComplexity);
    mul(FillStyle::Progressive, 0.2 + 1.6 * ctl.fillComplexity);
    mul(FillStyle::ThirtySecond, 0.3 + 1.4 * ctl.fillIntensity);
    mul(FillStyle::TomRun, 0.4 + 1.2 * ctl.tomActivity);
    mul(FillStyle::TomCombo, 0.3 + 1.4 * ctl.tomActivity * ctl.fillComplexity);
    mul(FillStyle::DoubleBassUnder, 0.3 + 1.4 * ctl.doubleBass);
    mul(FillStyle::BlastTransition, c.style->groove == GrooveStyle::Blast ? 2.5 : 0.3);
    mul(FillStyle::SnareRoll, 1.4 - ctl.tomActivity);
    if (len <= kPPQ) { mul(FillStyle::Progressive, 0.3); mul(FillStyle::TomCombo, 0.5); mul(FillStyle::DoubleBassUnder, 0.6); }
    if (len < kPPQ) { mul(FillStyle::CymbalStabs, 0.3); }
    w[0] = 0;
    w[static_cast<size_t>(FillStyle::Ending)] = 0;
    return static_cast<FillStyle>(rng.weighted(std::vector<double>(w.begin(), w.end())));
}

Tick chooseStep(const BarContext& c, FillStyle f) {
    const double handSingles = c.limits.handSinglesPerSec;
    auto alt = [&](Tick st) { return c.stepRate(st) / 2.0 <= handSingles; };  // alternating hands
    const bool slow = c.stepRate(kSixteenth) < 7.5;
    switch (f) {
        case FillStyle::ThirtySecond: return alt(k32) ? k32 : (alt(k16t) ? k16t : kSixteenth);
        case FillStyle::Triplet: return alt(k16t) && c.stepRate(k16t) < 14 ? k16t : k8t;
        case FillStyle::SnareRoll:
        case FillStyle::BlastTransition:
            return (alt(k32) && c.ctl.fillIntensity > 0.55) ? k32 : (alt(kSixteenth) ? kSixteenth : kEighth);
        case FillStyle::CymbalStabs: return kSixteenth;
        default:
            if (slow && c.ctl.fillComplexity > 0.5 && alt(k32)) return k32;
            if (slow && alt(k16t) && c.ctl.fillComplexity > 0.3) return k16t;
            return alt(kSixteenth) ? kSixteenth : kEighth;
    }
}

// Sticking vocabulary.
std::vector<std::string> cellsFor(FillStyle f, const BarContext& c, Tick step) {
    const bool doublesOk = c.stepRate(step) <= c.limits.handSinglesPerSec * c.limits.handDoublesFactor;
    std::vector<std::string> v;
    switch (f) {
        case FillStyle::SnareRoll: v = {"RL"}; if (doublesOk) v.push_back("RRLL"); break;
        case FillStyle::TomRun: v = {"RL", "RLRL"}; break;
        case FillStyle::KickSnareLinear: v = {"RLK", "RLRK", "RLKK", "RRLK"}; break;
        case FillStyle::Sixteenth: v = {"RL", "RLRL", "RLRR", "LRLL"}; if (doublesOk) v.push_back("RRLL"); break;
        case FillStyle::ThirtySecond: v = {"RL", "RLRL"}; if (doublesOk) v.push_back("RLLRRL"); break;
        case FillStyle::Triplet: v = {"RLK", "RLL", "RLR"}; break;
        case FillStyle::Technical: v = {"RLRLK", "RLRKK", "RLKRLKK", "RLK", "RLRK"}; if (doublesOk) v.push_back("RLLRRL"); break;
        case FillStyle::Progressive: v = {"RLL", "RLRLL", "RLK", "RLRLK"}; break;
        case FillStyle::TomCombo: v = {"RL", "RLRK"}; if (doublesOk) v.push_back("RRLL"); break;
        case FillStyle::DoubleBassUnder: v = {"RL"}; break;
        default: v = {"RL"}; break;
    }
    return v;
}

// Contour: which surface each cell lands on, as a fraction through the fill (0 = snare/high, 1 = lowest tom).
int contourSurface(int cell, int cells, int nSurf, int shape) {
    if (nSurf <= 1 || cells <= 1) return 0;
    double x = static_cast<double>(cell) / (cells - 1);
    double y = 0;
    switch (shape) {
        case 0: y = x; break;                                     // descending
        case 1: y = 1.0 - x; break;                               // ascending
        case 2: y = x < 0.6 ? x / 0.6 : 1.0 - (x - 0.6) / 0.4 * 0.7; break;  // down then back up
        default: y = x; break;
    }
    return std::clamp(static_cast<int>(std::lround(y * (nSurf - 1))), 0, nSurf - 1);
}

void emitStrokes(BarContext& c, const std::vector<Stroke>& strokes, Tick from, Tick step, Rng& rng, Sink& s,
                 const std::vector<Articulation>& surf, int vStart, int vEnd, bool flams, uint16_t extraFlags) {
    const int n = static_cast<int>(strokes.size());
    const Tick flamTicks = std::max<Tick>(12, secondsToTicks(0.024, c.bpm));
    char prevWho = '.';
    for (int i = 0; i < n; ++i) {
        const Stroke& st = strokes[static_cast<size_t>(i)];
        const Tick t = from + static_cast<Tick>(i) * step;
        if (st.who == '.') { prevWho = '.'; continue; }
        const double prog = n > 1 ? static_cast<double>(i) / (n - 1) : 1.0;
        int vel = static_cast<int>(vStart + (vEnd - vStart) * prog);
        if (st.accent) vel += 8; else vel -= 6;
        if (st.who == 'K') {
            s.add(t, Articulation::Kick, std::max(vel, 96), c.takeFoot(), kFlagFill | (st.accent ? kFlagAccent : 0) | extraFlags);
            prevWho = 'K';
            continue;
        }
        const Limb hand = st.who == 'R' ? Limb::RightHand : Limb::LeftHand;
        Articulation a = surf[static_cast<size_t>(st.surface)];
        s.add(t, a, vel, hand, kFlagFill | (st.accent ? kFlagAccent : 0) | extraFlags);
        // Flam: grace note from the other hand, only when that hand did not just play.
        if (flams && st.accent && prevWho != (hand == Limb::RightHand ? 'L' : 'R') && rng.chance(0.3 + 0.4 * c.ctl.fillComplexity)) {
            const Limb other = hand == Limb::RightHand ? Limb::LeftHand : Limb::RightHand;
            int gs = st.surface;
            if (other == Limb::LeftHand && gs > 0) gs -= 1;  // left hand grace on the higher drum
            Hit& g = s.add(t - flamTicks, surf[static_cast<size_t>(gs)], std::max(30, vel * 55 / 100), other, kFlagGrace | kFlagFill | extraFlags);
            g.gridTick = t;  // musically attached to the main stroke
        }
        prevWho = st.who;
    }
}

}  // namespace

void renderFill(BarContext& c, FillStyle f, Tick from, Tick to, Rng& rng, Sink& s, bool endsSong) {
    const Tick len = to - from;
    if (len <= 0) return;
    if (endsSong) f = FillStyle::Ending;
    if (f == FillStyle::Auto) f = chooseStyle(c, rng, len);
    const auto surf = surfacesFor(c);
    const int nSurf = static_cast<int>(surf.size());
    const auto& ctl = c.ctl;
    const int vStart = static_cast<int>(78 + 18 * ctl.fillIntensity);
    const int vEnd = static_cast<int>(108 + 14 * ctl.fillIntensity);
    const bool flams = c.hum.flams;

    if (f == FillStyle::CymbalStabs) {
        // Kick + cymbal stabs on a 3-3-2 grouping, snare pickup at the end.
        const int steps = static_cast<int>(len / kSixteenth);
        const Articulation cym = substitute(c, ctl.intensity > 0.75 ? Articulation::China : c.style->crashB);
        int i = 0;
        const int groups[] = {3, 3, 2};
        int gi = 0;
        while (i < steps) {
            Tick t = from + i * kSixteenth;
            s.add(t, cym, 118, Limb::RightHand, kFlagFill | kFlagAccent);
            s.add(t, Articulation::Kick, 116, c.leadFoot(), kFlagFill | kFlagAccent);
            if (ctl.fillComplexity > 0.5 && i + 1 < steps)
                s.add(t + kSixteenth, Articulation::SnareCenter, 70, Limb::LeftHand, kFlagFill);
            i += groups[gi++ % 3];
        }
        if (steps >= 2) {
            Tick t = to - kSixteenth;
            s.add(t, Articulation::SnareCenter, 120, Limb::LeftHand, kFlagFill | kFlagAccent);
            s.add(t, substitute(c, Articulation::FloorTom1), 118, Limb::RightHand, kFlagFill | kFlagAccent);
        }
        return;
    }

    if (f == FillStyle::BlastTransition) {
        // Building snare stream (8ths → 16ths → 32nds if playable) with kicks on every 8th.
        const Tick steps[] = {kEighth, kSixteenth, k32};
        Tick t = from;
        const Tick third = std::max<Tick>(kSixteenth, len / 3);
        int stage = 0;
        Limb hand = Limb::RightHand;
        while (t < to) {
            Tick st = steps[stage];
            if (c.stepRate(st) / 2.0 > c.limits.handSinglesPerSec) st = steps[std::max(0, stage - 1)];
            const double prog = static_cast<double>(t - from) / static_cast<double>(len);
            s.add(t, Articulation::SnareCenter, static_cast<int>(84 + 36 * prog), hand, kFlagFill);
            hand = hand == Limb::RightHand ? Limb::LeftHand : Limb::RightHand;
            if ((t - from) % kEighth == 0) s.add(t, Articulation::Kick, 108, c.takeFoot(), kFlagFill);
            t += st;
            if (t - from >= third * (stage + 1) && stage < 2) stage++;
        }
        return;
    }

    Tick step = chooseStep(c, f);
    if (f == FillStyle::Ending) step = c.stepRate(k32) / 2.0 <= c.limits.handSinglesPerSec ? k32 : kSixteenth;
    const int n = static_cast<int>(len / step);
    if (n <= 0) return;

    std::vector<Stroke> strokes;
    strokes.reserve(static_cast<size_t>(n));
    int shape = rng.chance(0.65) ? 0 : (rng.chance(0.5) ? 1 : 2);
    if (f == FillStyle::Ending) shape = 0;

    if (f == FillStyle::DoubleBassUnder) {
        // Hands: 8ths (or 16ths if playable) down the toms; feet: continuous stream.
        const Tick handStep = c.stepRate(kSixteenth) / 2.0 <= c.limits.handSinglesPerSec ? kSixteenth : kEighth;
        const int hn = static_cast<int>(len / handStep);
        for (int i = 0; i < hn; ++i) {
            Stroke st{(i % 2 == 0) ? 'R' : 'L', i % 2 == 0, contourSurface(i / 2, std::max(1, hn / 2), nSurf, shape)};
            strokes.push_back(st);
        }
        emitStrokes(c, strokes, from, handStep, rng, s, surf, vStart, vEnd, flams, kFlagNone);
        KickPattern k = feasibleKick(c, KickPattern::Straight16);
        renderKickPattern(c, k, from, to, rng, s, 106);
        for (auto& h : s.hits()) if (h.gridTick >= from && h.gridTick < to && h.art == Articulation::Kick) h.flags |= kFlagFill;
        return;
    }

    std::vector<std::string> cells = cellsFor(f, c, step);
    if (f == FillStyle::Ending) cells = {"RL", "RLRL"};
    // Fill the stroke buffer with cells; cells may be cut at the end of the fill.
    std::vector<int> cellOf;
    int cellIndex = 0;
    while (static_cast<int>(strokes.size()) < n) {
        const std::string& cell = rng.pick(cells);
        for (size_t k = 0; k < cell.size() && static_cast<int>(strokes.size()) < n; ++k) {
            strokes.push_back({cell[k], k == 0, 0});
            cellOf.push_back(cellIndex);
        }
        ++cellIndex;
    }
    const int cellsTotal = cellIndex;

    // Voicing.
    for (size_t i = 0; i < strokes.size(); ++i) {
        Stroke& st = strokes[i];
        if (st.who == 'K') continue;
        int surface = 0;
        switch (f) {
            case FillStyle::SnareRoll:
            case FillStyle::KickSnareLinear:
                surface = 0;
                if (f == FillStyle::KickSnareLinear && ctl.tomActivity > 0.5 && st.accent) surface = contourSurface(cellOf[i], cellsTotal, nSurf, shape);
                break;
            case FillStyle::Sixteenth:
                surface = (cellOf[i] % 2 == 0) ? 0 : contourSurface(cellOf[i], cellsTotal, nSurf, shape);
                break;
            case FillStyle::Progressive:
                // Accents on the lowest drum outline the odd grouping.
                surface = st.accent ? nSurf - 1 : (st.who == 'L' ? 0 : std::min(1, nSurf - 1));
                break;
            case FillStyle::TomCombo: {
                int base = contourSurface(cellOf[i], cellsTotal, nSurf, shape);
                // Split hands across two adjacent toms: right hand lower, left hand higher.
                surface = st.who == 'R' ? std::min(nSurf - 1, std::max(1, base)) : std::max(0, std::max(1, base) - 1);
                break;
            }
            default:
                surface = contourSurface(cellOf[i], cellsTotal, nSurf, shape);
                break;
        }
        st.surface = surface;
    }
    // Left hand never sits to the right of where the right hand just was (no arm crossing).
    int lastR = 0;
    for (auto& st : strokes) {
        if (st.who == 'R') lastR = st.surface;
        else if (st.who == 'L' && st.surface > lastR + 1) st.surface = lastR + 1;
    }
    // Snare rolls: inner strokes softer for a natural roll; open accents only on cell starts.
    int vs = vStart, ve = vEnd;
    if (f == FillStyle::SnareRoll) { vs -= 14; }
    emitStrokes(c, strokes, from, step, rng, s, surf, vs, ve, flams && f != FillStyle::SnareRoll, f == FillStyle::Ending ? kFlagEnding : kFlagNone);

    // Feet: unison kick with the first stroke, and on accents for heavy fills.
    bool hasKickStrokes = false;
    for (auto& st : strokes) if (st.who == 'K') hasKickStrokes = true;
    if (!hasKickStrokes) {
        s.add(from, Articulation::Kick, 110, c.leadFoot(), kFlagFill | kFlagAccent);
        if (ctl.fillIntensity > 0.6 && c.kit->doublePedal) {
            for (size_t i = 1; i < strokes.size(); ++i) {
                Tick t = from + static_cast<Tick>(i) * step;
                if (strokes[i].accent && (t - from) % kEighth == 0 && rng.chance(ctl.fillIntensity - 0.3))
                    s.add(t, Articulation::Kick, 104, c.takeFoot(), kFlagFill);
            }
        }
    }
}

}  // namespace detail
}  // namespace mdm
