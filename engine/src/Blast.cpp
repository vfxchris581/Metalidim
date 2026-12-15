// Blast-beat engine. Picks a playable grid (32nds, 16ths or 8ths) for the tempo and skill level,
// then lays out limbs the way each blast is actually played.
#include <algorithm>

#include "Patterns.h"

namespace mdm {
namespace detail {

namespace {

// hand: busiest hand's stroke rate; kicks: total kick rate (split across feet when needed);
// gravity: one-handed gravity-roll rate. All are multiples of the grid rate.
struct Req { double hand; double kicks; double gravity; };

Req requirement(BlastStyle b) {
    switch (b) {
        case BlastStyle::Traditional:
        case BlastStyle::Alternate:
        case BlastStyle::KickSnareAlternating:
        case BlastStyle::Hammer: return {0.5, 0.5, 0};
        case BlastStyle::Bomb: return {0.5, 1.0, 0};
        case BlastStyle::Gravity: return {0.25, 0.5, 1.0};
        case BlastStyle::Hyper: return {0.5, 1.0, 0};
        case BlastStyle::SnareLed: return {0.5, 0.5, 0};
        case BlastStyle::CymbalLed: return {1.0, 1.0, 0};
        default: return {0.5, 0.5, 0};
    }
}

bool playable(const BarContext& c, BlastStyle b, Tick step) {
    const double g = c.stepRate(step);
    const Req r = requirement(b);
    double perFoot = r.kicks * g;
    if (c.kit->doublePedal && perFoot > c.limits.footPerSec) perFoot /= 2;
    if (perFoot > c.limits.footPerSec * 1.02) return false;
    if (r.hand * g > c.limits.handSinglesPerSec * 1.02) return false;
    if (r.gravity > 0 && r.gravity * g > c.limits.gravityPerSec) return false;
    return true;
}

Tick chooseStep(const BarContext& c, BlastStyle b) {
    // Blasts sit in a band of roughly 12–19 grid notes per second; slower tempos double the grid.
    const double target = 11.0 + 8.0 * c.ctl.blast;
    const Tick candidates[] = {kPPQ / 8, kSixteenth, kEighth};
    Tick best = kEighth;
    double bestErr = 1e9;
    for (Tick st : candidates) {
        if (!playable(c, b, st)) continue;
        double err = std::abs(c.stepRate(st) - target);
        if (err < bestErr) { bestErr = err; best = st; }
    }
    return best;
}

void blastSegment(BarContext& c, BlastStyle b, Tick segFrom, Tick segTo, Tick from, Tick to, Rng& rng, Sink& s) {
    const Tick step = chooseStep(c, b);
    const Articulation cym = cymbalArticulation(c, c.style->cymbal);
    const Articulation snare = c.style->backbeat == Articulation::SnareRimshot ? Articulation::SnareRimshot : Articulation::SnareCenter;
    const bool dbl = c.kit->doublePedal;
    const bool oneFootOk = c.stepRate(step) * 0.5 <= c.limits.footPerSec;
    int idx = 0;
    Limb snareHand = Limb::LeftHand;
    (void)snareHand;
    for (Tick t = segFrom; t < segTo; t += step, ++idx) {
        if (t < from || t >= to) continue;
        const Tick pos = t - c.barStart;
        const bool beat = pos % kPPQ == 0;
        const bool even = idx % 2 == 0;
        const int cv = beat ? 116 : 104;
        auto kick = [&](int v) {
            Limb f = (dbl && !oneFootOk) ? c.takeFoot() : Limb::RightFoot;
            s.add(t, Articulation::Kick, v, f, beat ? kFlagAccent : kFlagNone);
        };
        auto kickAlt = [&](int v) { s.add(t, Articulation::Kick, v, dbl ? c.takeFoot() : Limb::RightFoot, beat ? kFlagAccent : kFlagNone); };
        switch (b) {
            case BlastStyle::Traditional:
                if (even) { kick(110); s.add(t, cym, cv, Limb::RightHand, beat ? kFlagAccent : kFlagNone); }
                else s.add(t, snare, 108, Limb::LeftHand, kFlagNone);
                break;
            case BlastStyle::Alternate:
                if (even) { s.add(t, snare, 110, Limb::LeftHand, kFlagNone); s.add(t, cym, cv, Limb::RightHand, beat ? kFlagAccent : kFlagNone); }
                else kick(108);
                break;
            case BlastStyle::Bomb:
                kickAlt(106);
                if (even) { s.add(t, snare, 110, Limb::LeftHand, kFlagNone); s.add(t, cym, cv, Limb::RightHand, beat ? kFlagAccent : kFlagNone); }
                break;
            case BlastStyle::Gravity: {
                // One-handed gravity roll on the snare: push (accent) / pull (soft) alternation.
                s.add(t, snare, even ? 112 : 92, Limb::LeftHand, kFlagGravity | (even ? kFlagAccent : 0));
                if (beat) s.add(t, cym, 116, Limb::RightHand, kFlagAccent);
                if (idx % 4 == 0 || (idx % 2 == 0 && c.ctl.doubleBass > 0.5)) kickAlt(106);
                break;
            }
            case BlastStyle::Hyper:
                // Kick and snare in unison on every grid note, hands alternating (right hand on even
                // notes, left on odd). On the beat the right hand plays the cymbal instead.
                kickAlt(108);
                if (idx % 2 == 0) {
                    if (beat) s.add(t, cym, 118, Limb::RightHand, kFlagAccent);
                    else s.add(t, snare, 104, Limb::RightHand, kFlagNone);
                } else {
                    s.add(t, snare, 106, Limb::LeftHand, kFlagNone);
                }
                break;
            case BlastStyle::KickSnareAlternating:
                if (even) { kick(110); if (beat) s.add(t, cym, 116, Limb::RightHand, kFlagAccent); }
                else s.add(t, snare, 108, Limb::LeftHand, kFlagNone);
                break;
            case BlastStyle::SnareLed:
                snareHand = (idx % 2 == 0) ? Limb::RightHand : Limb::LeftHand;
                s.add(t, snare, beat ? 118 : 100, snareHand, beat ? kFlagAccent : kFlagNone);
                if (even) kickAlt(106);
                break;
            case BlastStyle::CymbalLed:
                s.add(t, cym, cv, Limb::RightHand, beat ? kFlagAccent : kFlagNone);
                kickAlt(106);
                for (Tick bb : c.meter->backbeats())
                    if (bb == pos) s.add(t, snare, 118, Limb::LeftHand, kFlagBackbeat | kFlagAccent);
                break;
            case BlastStyle::Hammer:
                if (even) {
                    kick(112);
                    s.add(t, snare, 112, Limb::LeftHand, kFlagNone);
                    s.add(t, cym, cv, Limb::RightHand, beat ? kFlagAccent : kFlagNone);
                }
                break;
            default: break;
        }
    }
    (void)rng;
}

}  // namespace

void renderBlast(BarContext& c, BlastStyle b, Tick from, Tick to, Rng& rng, Sink& s) {
    if (b == BlastStyle::Auto) b = BlastStyle::Traditional;
    if (b != BlastStyle::Technical) {
        // Fall back to a style the drummer can play at this tempo.
        if (!playable(c, b, kEighth)) {
            const BlastStyle order[] = {BlastStyle::Traditional, BlastStyle::Hammer, BlastStyle::KickSnareAlternating};
            for (BlastStyle o : order) if (playable(c, o, kEighth)) { b = o; break; }
        }
        blastSegment(c, b, c.barStart, c.barEnd(), from, to, rng, s);
        if (c.barIndex == 0 || c.variation > 0) {
            // Crash on the downbeat of blast phrases (with the right hand on the crash instead of the ride).
            Tick t = c.barStart;
            if (t >= from && t < to) {
                for (auto& h : s.hits())
                    if (h.gridTick == t && h.limb == Limb::RightHand && isCymbal(h.art)) {
                        h.art = c.style->crashA; h.velocity = h.baseVelocity = 120;
                    }
            }
        }
        return;
    }
    // Technical: change blast type every pulse pair, including a gravity or hyper burst at the end.
    const auto& pulses = c.meter->pulses();
    std::vector<BlastStyle> palette = {BlastStyle::Traditional, BlastStyle::Bomb, BlastStyle::Hammer, BlastStyle::Gravity,
                                       BlastStyle::Hyper, BlastStyle::Alternate};
    std::vector<BlastStyle> usable;
    for (auto x : palette) if (playable(c, x, chooseStep(c, x))) usable.push_back(x);
    if (usable.empty()) usable.push_back(BlastStyle::Traditional);
    for (size_t p = 0; p < pulses.size(); p += 2) {
        Tick a = c.barStart + pulses[p];
        Tick e = c.barStart + (p + 2 < pulses.size() ? pulses[p + 2] : c.meter->barTicks());
        BlastStyle pick = (p + 2 >= pulses.size() && c.variation > 0) ? usable.back() : rng.pick(usable);
        blastSegment(c, pick, a, e, from, to, rng, s);
    }
}

}  // namespace detail
}  // namespace mdm
