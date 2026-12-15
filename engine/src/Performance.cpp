#include "metalidim/Performance.h"

#include <algorithm>
#include <cmath>
#include <map>

namespace mdm {

namespace {

bool reassignable(const Hit& h, bool doublePedal) {
    if (h.art == Articulation::Kick) return doublePedal;
    if (!isHandPlayed(h.art)) return false;
    const KitPiece p = pieceOf(h.art);
    return p != KitPiece::Ride;
}

Limb partner(Limb l) {
    switch (l) {
        case Limb::RightHand: return Limb::LeftHand;
        case Limb::LeftHand: return Limb::RightHand;
        case Limb::RightFoot: return Limb::LeftFoot;
        case Limb::LeftFoot: return Limb::RightFoot;
        default: return Limb::None;
    }
}

constexpr uint16_t kMoved = 0x4000;  // internal: limb already reassigned once

Tick timeOf(const Hit& h, bool humanized) { return humanized ? h.tick : h.gridTick; }

}  // namespace

void sortHits(std::vector<Hit>& hits) {
    std::stable_sort(hits.begin(), hits.end(), [](const Hit& a, const Hit& b) {
        if (a.gridTick != b.gridTick) return a.gridTick < b.gridTick;
        return static_cast<int>(a.art) < static_cast<int>(b.art);
    });
}

void assignDefaultLimbs(std::vector<Hit>& hits, bool leadRightFoot) {
    for (auto& h : hits) {
        if (h.limb != Limb::None) continue;
        switch (pieceOf(h.art)) {
            case KitPiece::Kick: h.limb = leadRightFoot ? Limb::RightFoot : Limb::LeftFoot; break;
            case KitPiece::Snare: h.limb = Limb::LeftHand; break;
            case KitPiece::HiHat:
                h.limb = isHandPlayed(h.art) ? Limb::RightHand : Limb::LeftFoot; break;
            case KitPiece::CrashL: case KitPiece::Tom1: case KitPiece::Splash: h.limb = Limb::LeftHand; break;
            default: h.limb = Limb::RightHand; break;
        }
    }
}

PhysicalModel::PhysicalModel(SkillLevel skill, const KitConfig& kit, double bpm)
    : skill_(skill), lim_(limitsFor(skill)), kit_(kit), bpm_(bpm) {}

double PhysicalModel::piecePosition(KitPiece p) {
    switch (p) {
        case KitPiece::HiHat: return -2.0;
        case KitPiece::CrashL: return -1.6;
        case KitPiece::Snare: return -1.0;
        case KitPiece::Splash: return -0.6;
        case KitPiece::Tom1: return -0.4;
        case KitPiece::Stack: return 0.2;
        case KitPiece::Tom2: return 0.2;
        case KitPiece::Tom3: return 0.7;
        case KitPiece::CrashR: return 1.3;
        case KitPiece::FloorTom1: return 1.4;
        case KitPiece::Ride: return 1.8;
        case KitPiece::FloorTom2: return 2.0;
        case KitPiece::China: return 2.4;
        default: return 0.0;
    }
}

int PhysicalModel::priority(const Hit& h) {
    int p;
    switch (h.art) {
        case Articulation::Kick: p = 60; break;
        case Articulation::SnareCenter: case Articulation::SnareRimshot: p = 55; break;
        case Articulation::Crash1: case Articulation::Crash2: case Articulation::China: case Articulation::Stack:
        case Articulation::Splash: p = 50; break;
        case Articulation::SnareGhost: p = 10; break;
        case Articulation::HiHatPedal: case Articulation::HiHatPedalSplash: p = 20; break;
        case Articulation::SnareSidestick: p = 30; break;
        default: p = isTom(h.art) ? 45 : 35; break;
    }
    if (h.flags & (kFlagAccent | kFlagBackbeat | kFlagDownbeat | kFlagTransition | kFlagEnding)) p += 30;
    if (h.flags & kFlagGrace) p = 5;
    if (h.flags & kFlagUser) p += 1000;
    return p;
}

double PhysicalModel::minInterval(Limb limb, const Hit& prev, const Hit& next) const {
    if (isFoot(limb)) return 1.0 / lim_.footPerSec;
    double base = 1.0 / lim_.handSinglesPerSec;
    if ((prev.flags & kFlagGravity) && (next.flags & kFlagGravity)) return 1.0 / lim_.gravityPerSec;
    const KitPiece a = pieceOf(prev.art), b = pieceOf(next.art);
    if (a == b) return base / lim_.handDoublesFactor;  // a double stroke on one surface (see triple rule)
    const double dist = std::abs(piecePosition(a) - piecePosition(b));
    return std::max(base, base * (0.55 + 0.28 * dist));
}

PlayabilityReport PhysicalModel::enforce(std::vector<Hit>& hits) const {
    PlayabilityReport rep;
    // Grace notes that fall before the start lose their anchor.
    hits.erase(std::remove_if(hits.begin(), hits.end(), [](const Hit& h) { return h.gridTick < 0 && !(h.flags & kFlagUser); }), hits.end());
    for (auto& h : hits) if (h.gridTick < 0) h.gridTick = h.tick = 0;
    assignDefaultLimbs(hits, true);
    if (!kit_.doublePedal)
        for (auto& h : hits) if (h.art == Articulation::Kick) h.limb = Limb::RightFoot;
    for (auto& h : hits) if (h.flags & kFlagGrace) h.tick = h.gridTick - std::max<Tick>(1, secondsToTicks(0.024, bpm_));
    sortHits(hits);

    // 1. Exact duplicates and same-piece collisions at one moment.
    {
        std::vector<Hit> out;
        out.reserve(hits.size());
        for (const Hit& h : hits) {
            bool merged = false;
            for (auto it = out.rbegin(); it != out.rend() && it->gridTick == h.gridTick; ++it) {
                if ((it->flags & kFlagGrace) != (h.flags & kFlagGrace)) continue;
                const bool samePiece = pieceOf(it->art) == pieceOf(h.art);
                const bool chokePair = (it->art == Articulation::Crash1Choke || it->art == Articulation::Crash2Choke ||
                                        h.art == Articulation::Crash1Choke || h.art == Articulation::Crash2Choke);
                const bool pedalAndHand = pieceOf(h.art) == KitPiece::HiHat && (isHandPlayed(h.art) != isHandPlayed(it->art));
                if (samePiece && !chokePair && !pedalAndHand) {
                    if (priority(h) > priority(*it)) { uint16_t f = it->flags; *it = h; it->flags |= (f & kFlagUser); }
                    it->velocity = std::max(it->velocity, h.velocity);
                    it->baseVelocity = std::max(it->baseVelocity, h.baseVelocity);
                    rep.duplicatesRemoved++;
                    merged = true;
                    break;
                }
            }
            if (!merged) out.push_back(h);
        }
        hits.swap(out);
    }

    // Steps 2-4 interact (a reassigned kick can land next to a hat pedal, a hat moved to the
    // ride changes hand travel), so they repeat until nothing changes.
    for (int round = 0; round < 4; ++round) {
        const size_t sizeBefore = hits.size();
        const int movedBefore = rep.limbsReassigned + rep.hatsMovedToRide + rep.notesDropped;
        // 2. Left foot busy on the kick: closed hats go to the ride (no clutch), pedal notes drop.
        {
            std::vector<Tick> lfKicks;
            for (const Hit& h : hits) if (h.art == Articulation::Kick && h.limb == Limb::LeftFoot) lfKicks.push_back(h.gridTick);
            const Tick window = kPPQ;  // the foot cannot be both on the hat and playing kicks within a beat
            auto lfBusyNear = [&](Tick t, Tick w) {
                auto it = std::lower_bound(lfKicks.begin(), lfKicks.end(), t - w);
                return it != lfKicks.end() && *it <= t + w;
            };
            const Tick footGap = secondsToTicks(1.0 / lim_.footPerSec, bpm_);
            std::vector<Hit> out;
            for (Hit h : hits) {
                if (!lfKicks.empty()) {
                    if ((h.art == Articulation::HiHatPedal || h.art == Articulation::HiHatPedalSplash) && lfBusyNear(h.gridTick, footGap)) {
                        if (!(h.flags & kFlagUser)) { rep.notesDropped++; continue; }
                    }
                    if (!kit_.hiHatClutch && (h.art == Articulation::HiHatClosed || h.art == Articulation::HiHatTight) &&
                        !(h.flags & kFlagUser) && lfBusyNear(h.gridTick, window)) {
                        h.art = Articulation::RideBow;
                        rep.hatsMovedToRide++;
                    }
                }
                out.push_back(h);
            }
            hits.swap(out);
        }

        // 3. Limb capacity per moment: two hands, two feet, one stroke each.
        {
            size_t i = 0;
            while (i < hits.size()) {
                size_t j = i;
                while (j < hits.size() && hits[j].gridTick == hits[i].gridTick) ++j;
                std::vector<size_t> idx;
                for (size_t k = i; k < j; ++k) if (!(hits[k].flags & kFlagGrace)) idx.push_back(k);
                std::sort(idx.begin(), idx.end(), [&](size_t a, size_t b) { return priority(hits[a]) > priority(hits[b]); });
                bool used[4] = {false, false, false, false};
                for (size_t k : idx) {
                    Hit& h = hits[k];
                    int li = static_cast<int>(h.limb);
                    if (li > 3) continue;
                    if (!used[li]) { used[li] = true; continue; }
                    Limb alt = partner(h.limb);
                    if (reassignable(h, kit_.doublePedal) && !used[static_cast<int>(alt)]) {
                        h.limb = alt; used[static_cast<int>(alt)] = true; rep.limbsReassigned++;
                    } else if (!(h.flags & kFlagUser)) {
                        h.flags |= 0x8000;  // mark for removal
                        rep.notesDropped++;
                    }
                }
                i = j;
            }
            hits.erase(std::remove_if(hits.begin(), hits.end(), [](const Hit& h) { return (h.flags & 0x8000) != 0; }), hits.end());
        }

        // 4. Stroke rates, double-stroke rules and travel time between pieces, per limb.
        for (int iteration = 0; iteration < 100000; ++iteration) {
            bool changed = false;
            std::map<Tick, int> occupancy[4];
            for (size_t k = 0; k < hits.size(); ++k) {
                const Hit& h = hits[k];
                if (h.limb == Limb::None || (h.flags & kFlagGrace)) continue;
                occupancy[static_cast<int>(h.limb)][h.gridTick]++;
            }
            auto limbFreeAround = [&](Limb l, const Hit& h) {
                const auto& occ = occupancy[static_cast<int>(l)];
                const Tick need = secondsToTicks(isFoot(l) ? 1.0 / lim_.footPerSec : 1.0 / lim_.handSinglesPerSec, bpm_);
                auto it = occ.lower_bound(h.gridTick - need + 1);
                return it == occ.end() || it->first > h.gridTick + need - 1;
            };
            for (int li = 0; li < 4 && !changed; ++li) {
                const Limb limb = static_cast<Limb>(li);
                std::vector<size_t> seq;
                for (size_t k = 0; k < hits.size(); ++k)
                    if (hits[k].limb == limb && !(hits[k].flags & kFlagGrace)) seq.push_back(k);
                bool prevFast = false;
                for (size_t s = 1; s < seq.size(); ++s) {
                    Hit& a = hits[seq[s - 1]];
                    Hit& b = hits[seq[s]];
                    const double dt = ticksToSeconds(b.gridTick - a.gridTick, bpm_);
                    double need = minInterval(limb, a, b);
                    const double single = isFoot(limb) ? 1.0 / lim_.footPerSec : 1.0 / lim_.handSinglesPerSec;
                    const bool gravity = (a.flags & kFlagGravity) && (b.flags & kFlagGravity);
                    if (isHand(limb) && !gravity && prevFast && need < single) need = single;  // no triple strokes
                    if (dt + 1e-6 >= need) { prevFast = isHand(limb) && !gravity && dt < single; continue; }
                    // Violation: move one of the two strokes to the partner limb, or drop the weaker one.
                    Limb alt = partner(limb);
                    if (!(b.flags & kMoved) && reassignable(b, kit_.doublePedal) && limbFreeAround(alt, b)) {
                        b.limb = alt; b.flags |= kMoved; rep.limbsReassigned++; changed = true; break;
                    }
                    if (!(a.flags & kMoved) && reassignable(a, kit_.doublePedal) && limbFreeAround(alt, a)) {
                        a.limb = alt; a.flags |= kMoved; rep.limbsReassigned++; changed = true; break;
                    }
                    Hit& victim = priority(a) < priority(b) ? a : b;
                    if (victim.flags & kFlagUser) continue;
                    victim.flags |= 0x8000;
                    rep.notesDropped++;
                    changed = true;
                    break;
                }
            }
            if (!changed) break;
            hits.erase(std::remove_if(hits.begin(), hits.end(), [](const Hit& h) { return (h.flags & 0x8000) != 0; }), hits.end());
        }

        if (hits.size() == sizeBefore && rep.limbsReassigned + rep.hatsMovedToRide + rep.notesDropped == movedBefore) break;
        sortHits(hits);
    }

    // 5. Grace notes need their hand free around them.
    {
        std::map<Tick, int> occ[4];
        for (const Hit& h : hits) if (h.limb != Limb::None && !(h.flags & kFlagGrace)) occ[static_cast<int>(h.limb)][h.gridTick]++;
        const Tick clear = secondsToTicks(0.5 / lim_.handSinglesPerSec, bpm_);
        std::vector<Hit> out;
        for (const Hit& h : hits) {
            if (h.flags & kFlagGrace) {
                const auto& o = occ[static_cast<int>(h.limb)];
                auto it = o.lower_bound(h.gridTick - clear);
                if (it != o.end() && it->first <= h.gridTick + clear / 2) { rep.notesDropped++; continue; }
            }
            out.push_back(h);
        }
        hits.swap(out);
    }
    for (auto& h : hits) h.flags &= static_cast<uint16_t>(~kMoved);
    sortHits(hits);
    return rep;
}

PlayabilityReport PhysicalModel::analyze(const std::vector<Hit>& in, bool useHumanizedTime) const {
    PlayabilityReport rep;
    std::vector<Hit> hits = in;
    std::stable_sort(hits.begin(), hits.end(), [&](const Hit& a, const Hit& b) { return timeOf(a, useHumanizedTime) < timeOf(b, useHumanizedTime); });
    // Same articulation twice at one moment.
    for (size_t i = 1; i < hits.size(); ++i)
        if (hits[i].art == hits[i - 1].art && !(hits[i].flags & kFlagGrace) && !(hits[i - 1].flags & kFlagGrace) &&
            timeOf(hits[i], useHumanizedTime) == timeOf(hits[i - 1], useHumanizedTime))
            rep.issues.push_back({hits[i].gridTick, hits[i].limb, std::string("duplicate ") + articulationName(hits[i].art)});
    // Per-limb timing (tolerance covers humanized micro-timing).
    const double tol = useHumanizedTime ? 0.82 : 0.999;
    for (int li = 0; li < 4; ++li) {
        const Limb limb = static_cast<Limb>(li);
        const Hit* prev = nullptr;
        bool prevFast = false;
        for (const Hit& h : hits) {
            if (h.limb != limb || (h.flags & kFlagGrace)) continue;
            if (prev) {
                const double dt = ticksToSeconds(timeOf(h, useHumanizedTime) - timeOf(*prev, useHumanizedTime), bpm_);
                double need = minInterval(limb, *prev, h);
                const double single = isFoot(limb) ? 1.0 / lim_.footPerSec : 1.0 / lim_.handSinglesPerSec;
                const bool gravity = (prev->flags & kFlagGravity) && (h.flags & kFlagGravity);
                if (isHand(limb) && !gravity && prevFast && need < single) need = single;
                if (dt < need * tol)
                    rep.issues.push_back({h.gridTick, limb, std::string(limbName(limb)) + " too fast: " + articulationName(prev->art) +
                                                                " -> " + articulationName(h.art)});
                prevFast = isHand(limb) && !gravity && dt < single;
            }
            prev = &h;
        }
    }
    // Left foot on hats and kick at once.
    for (const Hit& h : hits) {
        if (h.art != Articulation::Kick || h.limb != Limb::LeftFoot) continue;
        for (const Hit& o : hits)
            if ((o.art == Articulation::HiHatPedal || o.art == Articulation::HiHatPedalSplash) && o.gridTick == h.gridTick)
                rep.issues.push_back({h.gridTick, Limb::LeftFoot, "left foot on kick and hi-hat pedal at once"});
    }
    return rep;
}

}  // namespace mdm
