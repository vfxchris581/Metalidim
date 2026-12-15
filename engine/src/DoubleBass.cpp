// Double-bass engine: continuous, triplet, gallop, burst, syncopated and variable-speed kick patterns.
// Every pattern is checked against what two feet at the chosen skill level can physically sustain.
#include <algorithm>

#include "Patterns.h"

namespace mdm {
namespace detail {

namespace {
constexpr Tick k32 = kPPQ / 8;      // 120
constexpr Tick k16t = kPPQ / 6;     // 160
constexpr Tick k32t = kPPQ / 12;    // 80

int footCount(const BarContext& c) { return c.kit->doublePedal ? 2 : 1; }

bool ok(const BarContext& c, Tick step, double burstAllowance = 1.0) {
    return c.feasible(step, footCount(c), c.limits.footPerSec * burstAllowance);
}

void addKick(BarContext& c, Sink& s, Tick t, int vel, uint16_t flags = kFlagNone) {
    s.add(t, Articulation::Kick, vel, c.takeFoot(), flags);
}

void stream(BarContext& c, Tick step, Tick from, Tick to, Sink& s, int baseVel) {
    for (Tick t = c.barStart; t < c.barEnd(); t += step) {
        if (t < from || t >= to) continue;
        const Tick pos = t - c.barStart;
        const bool beat = pos % kPPQ == 0;
        addKick(c, s, t, baseVel + (beat ? 6 : 0), beat ? kFlagAccent : kFlagNone);
    }
}
}  // namespace

KickPattern feasibleKick(const BarContext& c, KickPattern k) {
    using K = KickPattern;
    for (int guard = 0; guard < 8; ++guard) {
        switch (k) {
            case K::Triplet32: if (!ok(c, k32t)) { k = K::Straight32; continue; } break;
            case K::Straight32: if (!ok(c, k32)) { k = K::Triplet16; continue; } break;
            case K::Triplet16: if (!ok(c, k16t)) { k = K::Straight16; continue; } break;
            case K::Straight16: if (!ok(c, kSixteenth)) { k = K::Alternating8; continue; } break;
            case K::Gallop:
            case K::ReverseGallop:
                if (!ok(c, kSixteenth, 1.15)) { k = K::Alternating8; continue; } break;
            case K::Bursts: if (!ok(c, kSixteenth)) { k = K::Alternating8; continue; } break;
            case K::Groove: if (!ok(c, kSixteenth)) { k = K::Alternating8; continue; } break;
            default: break;
        }
        break;
    }
    return k;
}

void renderKickPattern(BarContext& c, KickPattern k, Tick from, Tick to, Rng& rng, Sink& s, int baseVel) {
    using K = KickPattern;
    if (k == K::Auto) k = K::Straight16;
    k = feasibleKick(c, k);
    const double db = c.ctl.doubleBass;
    switch (k) {
        case K::Straight16: stream(c, kSixteenth, from, to, s, baseVel); break;
        case K::Straight32: stream(c, k32, from, to, s, baseVel - 4); break;
        case K::Triplet16: stream(c, k16t, from, to, s, baseVel - 2); break;
        case K::Triplet32: stream(c, k32t, from, to, s, baseVel - 6); break;
        case K::Alternating8: stream(c, kEighth, from, to, s, baseVel + 2); break;
        case K::Gallop:
        case K::ReverseGallop: {
            // Gallop "1 & a" = lead, lead, other; reverse gallop "1 e &" = lead, other, lead.
            // Both keep the lead foot on every beat and never repeat a foot on adjacent 16ths.
            const int a[3] = {0, 2, 3}, r[3] = {0, 1, 2};
            const int* pat = k == K::Gallop ? a : r;
            const Limb lead = c.kit->doublePedal ? c.leadFoot() : Limb::RightFoot;
            const Limb other = c.kit->doublePedal ? (lead == Limb::RightFoot ? Limb::LeftFoot : Limb::RightFoot) : Limb::RightFoot;
            const Limb feetG[3] = {lead, lead, other}, feetR[3] = {lead, other, lead};
            const Limb* feet = k == K::Gallop ? feetG : feetR;
            for (Tick beat = c.barStart; beat < c.barEnd(); beat += kPPQ) {
                for (int i = 0; i < 3; ++i) {
                    Tick t = beat + pat[i] * kSixteenth;
                    if (t >= from && t < to && t < c.barEnd())
                        s.add(t, Articulation::Kick, baseVel + (i == 0 ? 6 : 0), feet[i], i == 0 ? kFlagAccent : kFlagNone);
                }
            }
            *c.nextFoot = other;
            break;
        }
        case K::Groove: {
            // 16th double bass with musical gaps taken from the riff motif.
            const int steps = c.meter->sixteenthsPerBar();
            for (int i = 0; i < steps; ++i) {
                Tick t = c.barStart + i * kSixteenth;
                if (t < from || t >= to) continue;
                const bool beat = i % 4 == 0;
                const uint8_t m = c.style->motif.at(c.globalStep0 + i);
                if (!beat && m == 0 && !rng.chance(0.35 + 0.6 * db)) continue;
                addKick(c, s, t, baseVel + (beat ? 6 : 0), beat ? kFlagAccent : kFlagNone);
            }
            break;
        }
        case K::Bursts: {
            const Tick base = db > 0.6 ? kSixteenth : kEighth;
            const Tick burst = ok(c, k32, 1.12) ? k32 : (ok(c, k16t, 1.1) ? k16t : kSixteenth);
            const auto& pulses = c.meter->pulses();
            for (size_t p = 0; p < pulses.size(); ++p) {
                Tick ps = c.barStart + pulses[p];
                Tick pe = c.barStart + (p + 1 < pulses.size() ? pulses[p + 1] : c.meter->barTicks());
                const bool last = p + 1 == pulses.size();
                const bool doBurst = (last && c.variation > 0) || rng.chance(0.15 + 0.35 * c.ctl.technicalDifficulty);
                Tick step = doBurst ? burst : base;
                for (Tick t = ps; t < pe; t += step)
                    if (t >= from && t < to) addKick(c, s, t, baseVel + (t == ps ? 6 : (doBurst ? -4 : 0)), t == ps ? kFlagAccent : kFlagNone);
            }
            break;
        }
        case K::Syncopated: {
            const int steps = c.meter->sixteenthsPerBar();
            bool prev = false;
            for (int i = 0; i < steps; ++i) {
                Tick t = c.barStart + i * kSixteenth;
                const uint8_t m = c.style->motif.at(c.globalStep0 + i);
                if (t >= from && t < to && m) {
                    Limb f = prev ? c.takeFoot() : c.leadFoot();
                    if (!prev) *c.nextFoot = (f == Limb::RightFoot) ? Limb::LeftFoot : Limb::RightFoot;
                    if (!c.kit->doublePedal) f = Limb::RightFoot;
                    s.add(t, Articulation::Kick, m == 2 ? baseVel + 6 : baseVel, f, m == 2 ? kFlagAccent : kFlagNone);
                }
                prev = m != 0;
            }
            break;
        }
        case K::KickCymbal: {
            const int steps = c.meter->sixteenthsPerBar();
            const Articulation stab = substitute(c, c.ctl.intensity > 0.7 ? Articulation::China : c.style->crashB);
            for (int i = 0; i < steps; ++i) {
                Tick t = c.barStart + i * kSixteenth;
                if (t < from || t >= to) continue;
                const uint8_t m = c.style->motif.at(c.globalStep0 + i);
                const bool pulse = std::find(c.meter->pulses().begin(), c.meter->pulses().end(), t - c.barStart) != c.meter->pulses().end();
                if (m != 2 && !(pulse && i == 0)) continue;
                s.add(t, Articulation::Kick, baseVel + 8, c.leadFoot(), kFlagAccent);
                // Replace the right hand's time-keeping hit at this tick with the stab.
                bool replaced = false;
                for (auto& h : s.hits())
                    if (h.gridTick == t && h.limb == Limb::RightHand && isCymbal(h.art)) {
                        h.art = stab; h.velocity = h.baseVelocity = 118; h.flags |= kFlagAccent; replaced = true;
                    }
                if (!replaced) s.add(t, stab, 118, Limb::RightHand, kFlagAccent);
            }
            break;
        }
        case K::VariableSpeed: {
            const Tick levels[] = {kEighth, kSixteenth, k16t, k32};
            int maxLevel = 0;
            for (int i = 3; i >= 0; --i) if (ok(c, levels[i], i == 3 ? 1.1 : 1.0)) { maxLevel = i; break; }
            int level = std::min(1, maxLevel);
            const auto& pulses = c.meter->pulses();
            for (size_t p = 0; p < pulses.size(); ++p) {
                if (p > 0) {
                    const double up = 0.35 + 0.4 * c.ctl.technicalDifficulty;
                    if (rng.chance(up)) level = std::min(maxLevel, level + 1);
                    else if (rng.chance(0.4)) level = std::max(0, level - 1);
                }
                Tick ps = c.barStart + pulses[p];
                Tick pe = c.barStart + (p + 1 < pulses.size() ? pulses[p + 1] : c.meter->barTicks());
                for (Tick t = ps; t < pe; t += levels[level])
                    if (t >= from && t < to) addKick(c, s, t, baseVel + (t == ps ? 6 : -level), t == ps ? kFlagAccent : kFlagNone);
            }
            break;
        }
        default: stream(c, kSixteenth, from, to, s, baseVel); break;
    }
}

}  // namespace detail
}  // namespace mdm
