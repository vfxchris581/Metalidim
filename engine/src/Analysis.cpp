#include "metalidim/Analysis.h"

#include <algorithm>
#include <cmath>
#include <set>
#include <sstream>

namespace mdm {

void inferLimbs(std::vector<Hit>& hits, double bpm, SkillLevel skill, bool doublePedal) {
    const SkillLimits lim = limitsFor(skill);
    std::stable_sort(hits.begin(), hits.end(), [](const Hit& a, const Hit& b) { return a.tick < b.tick; });
    const Tick footGap = secondsToTicks(1.0 / lim.footPerSec, bpm);
    const Tick handGap = secondsToTicks(1.0 / lim.handSinglesPerSec, bpm);
    Tick lastKick = -1000000;
    Limb lastFoot = Limb::LeftFoot;
    Tick lastHandTick = -1000000;
    Limb lastHand = Limb::LeftHand;
    size_t i = 0;
    while (i < hits.size()) {
        size_t j = i;
        while (j < hits.size() && hits[j].tick == hits[i].tick) ++j;
        std::vector<Hit*> hands;
        for (size_t k = i; k < j; ++k) {
            Hit& h = hits[k];
            if (h.art == Articulation::Kick) {
                if (doublePedal && h.tick - lastKick < footGap) h.limb = lastFoot == Limb::RightFoot ? Limb::LeftFoot : Limb::RightFoot;
                else h.limb = Limb::RightFoot;
                lastKick = h.tick; lastFoot = h.limb;
            } else if (!isHandPlayed(h.art)) {
                h.limb = Limb::LeftFoot;
            } else {
                hands.push_back(&h);
            }
        }
        if (hands.size() >= 2) {
            std::sort(hands.begin(), hands.end(), [](const Hit* a, const Hit* b) {
                return PhysicalModel::piecePosition(pieceOf(a->art)) > PhysicalModel::piecePosition(pieceOf(b->art));
            });
            // Cymbal time-keeping stays with the right hand even when it is left of the other stroke.
            hands[0]->limb = Limb::RightHand;
            hands[1]->limb = Limb::LeftHand;
            if (isCymbal(hands[1]->art) && !isCymbal(hands[0]->art)) std::swap(hands[0]->limb, hands[1]->limb);
            for (size_t k = 2; k < hands.size(); ++k) hands[k]->limb = Limb::LeftHand;  // reported as conflict
            lastHand = Limb::LeftHand;
            lastHandTick = hits[i].tick;
        } else if (hands.size() == 1) {
            Hit& h = *hands[0];
            if (h.tick - lastHandTick < handGap * 2) h.limb = lastHand == Limb::RightHand ? Limb::LeftHand : Limb::RightHand;
            else h.limb = (pieceOf(h.art) == KitPiece::Snare || pieceOf(h.art) == KitPiece::Tom1) ? Limb::LeftHand : Limb::RightHand;
            if (pieceOf(h.art) == KitPiece::Ride || pieceOf(h.art) == KitPiece::HiHat) h.limb = Limb::RightHand;
            lastHand = h.limb;
            lastHandTick = h.tick;
        }
        i = j;
    }
}

PerformanceAnalysis analyzeHits(const std::vector<Hit>& hitsIn, double bpm, SkillLevel skill, const KitConfig& kit) {
    PerformanceAnalysis a;
    std::vector<Hit> hits = hitsIn;
    a.totalNotes = static_cast<int>(hits.size());
    double sum[5] = {0, 0, 0, 0, 0}, sq[5] = {0, 0, 0, 0, 0};
    std::set<int> kickVels;
    for (const Hit& h : hits) {
        a.perArticulation[static_cast<size_t>(h.art)]++;
        auto& g = a.groups[static_cast<size_t>(groupOf(h.art))];
        g.count++;
        g.velMin = std::min<int>(g.velMin, h.velocity);
        g.velMax = std::max<int>(g.velMax, h.velocity);
        sum[static_cast<int>(groupOf(h.art))] += h.velocity;
        const double offMs = ticksToSeconds(h.tick - h.gridTick, bpm) * 1000.0;
        sq[static_cast<int>(groupOf(h.art))] += offMs * offMs;
        if (h.art == Articulation::Kick) kickVels.insert(h.velocity);
    }
    for (int g = 0; g < 5; ++g) {
        auto& gs = a.groups[static_cast<size_t>(g)];
        if (gs.count) { gs.velMean = sum[g] / gs.count; gs.timingSpreadMs = std::sqrt(sq[g] / gs.count); }
        else { gs.velMin = 0; }
    }
    a.distinctVelocitiesKick = static_cast<int>(kickVels.size());
    bool anyLimb = false;
    for (const Hit& h : hits) if (h.limb != Limb::None) { anyLimb = true; break; }
    if (!anyLimb) inferLimbs(hits, bpm, skill, kit.doublePedal);
    // Peak rates over a sliding 1-second window.
    for (int li = 0; li < 4; ++li) {
        std::vector<Tick> t;
        for (const Hit& h : hits) if (static_cast<int>(h.limb) == li && !(h.flags & kFlagGrace)) t.push_back(h.tick);
        std::sort(t.begin(), t.end());
        const Tick win = secondsToTicks(1.0, bpm);
        size_t s = 0;
        double best = 0;
        for (size_t e = 0; e < t.size(); ++e) {
            while (t[e] - t[s] >= win) ++s;
            best = std::max(best, static_cast<double>(e - s + 1));
        }
        if (li >= 2) a.maxKickRatePerFoot = std::max(a.maxKickRatePerFoot, best);
        else a.maxHandRate = std::max(a.maxHandRate, best);
    }
    PhysicalModel pm(skill, kit, bpm);
    a.playability = pm.analyze(hits, true);
    return a;
}

PerformanceAnalysis analyzeMidi(const MidiFileInfo& info, const DrumMap& map, SkillLevel skill, const KitConfig& kit) {
    int unknown = 0;
    std::vector<Hit> hits = hitsFromMidi(info, map, &unknown);
    for (auto& h : hits) h.flags = 0;
    const double bpm = info.tempos.empty() ? 120.0 : info.tempos.front().bpm;
    PerformanceAnalysis a = analyzeHits(hits, bpm, skill, kit);
    if (unknown) a.playability.issues.push_back({0, Limb::None, std::to_string(unknown) + " notes not in the drum map"});
    for (const auto& p : info.problems) a.playability.issues.push_back({0, Limb::None, "MIDI: " + p});
    return a;
}

std::string PerformanceAnalysis::text() const {
    std::ostringstream o;
    o << "notes: " << totalNotes << "\n";
    for (int g = 0; g < static_cast<int>(TrackGroup::Count); ++g) {
        const auto& s = groups[static_cast<size_t>(g)];
        if (!s.count) continue;
        o << "  " << groupName(static_cast<TrackGroup>(g)) << ": " << s.count << " notes, velocity " << s.velMin << "-"
          << s.velMax << " (mean " << static_cast<int>(std::lround(s.velMean)) << "), timing spread "
          << static_cast<double>(std::lround(s.timingSpreadMs * 10)) / 10.0 << " ms\n";
    }
    o << "articulations:";
    for (int i = 0; i < kArticulationCount; ++i)
        if (perArticulation[static_cast<size_t>(i)]) o << " " << articulationId(static_cast<Articulation>(i)) << "=" << perArticulation[static_cast<size_t>(i)];
    o << "\npeak rate: hands " << maxHandRate << "/s per hand, feet " << maxKickRatePerFoot << "/s per foot\n";
    o << "playability: " << (playability.playable() ? "OK" : std::to_string(playability.issues.size()) + " issue(s)") << "\n";
    for (size_t i = 0; i < playability.issues.size() && i < 12; ++i)
        o << "  tick " << playability.issues[i].tick << ": " << playability.issues[i].what << "\n";
    return o.str();
}

}  // namespace mdm

namespace mdm {
std::string asciiTab(const std::vector<Hit>& hits, TimeSignature ts, int firstBar, int bars, Tick step) {
    const Tick barT = ts.ticksPerBar();
    const Tick from = barT * firstBar, to = barT * (firstBar + bars);
    if (step <= 0) {
        step = kSixteenth;
        for (const Hit& h : hits) {
            if (h.gridTick < from || h.gridTick >= to || (h.flags & kFlagGrace)) continue;
            if (h.gridTick % kSixteenth) { step = (h.gridTick % (kPPQ / 6) == 0 && step == kSixteenth) ? kPPQ / 6 : kPPQ / 8; }
        }
        if (step == kPPQ / 6) {
            for (const Hit& h : hits)
                if (h.gridTick >= from && h.gridTick < to && !(h.flags & kFlagGrace) && h.gridTick % (kPPQ / 6)) step = kPPQ / 24;
        }
    }
    static const Articulation order[] = {
        Articulation::Crash1, Articulation::Crash2, Articulation::Crash1Choke, Articulation::Crash2Choke, Articulation::China,
        Articulation::Stack, Articulation::Splash, Articulation::RideBell, Articulation::RideBow, Articulation::RideEdge,
        Articulation::HiHatOpen, Articulation::HiHatClosed, Articulation::HiHatTight, Articulation::Tom1, Articulation::Tom2,
        Articulation::Tom3, Articulation::SnareRimshot, Articulation::SnareCenter, Articulation::SnareGhost,
        Articulation::SnareSidestick, Articulation::FloorTom1, Articulation::FloorTom2, Articulation::Kick,
        Articulation::HiHatPedal, Articulation::HiHatPedalSplash};
    static const char* shortName[kArticulationCount] = {"BD", "SN", "RS", "SS", "gh", "HH", "Ht", "HO", "HP", "PS", "RD",
                                                        "RB", "RE", "C1", "C2", "c1", "c2", "CH", "SP", "ST", "T1", "T2",
                                                        "T3", "F1", "F2"};
    const int cols = static_cast<int>((to - from) / step);
    const int perBar = static_cast<int>(barT / step);
    std::ostringstream o;
    for (Articulation a : order) {
        std::string row(static_cast<size_t>(cols), '-');
        bool any = false;
        for (const Hit& h : hits) {
            if (h.art != a || h.gridTick < from || h.gridTick >= to) continue;
            int col = static_cast<int>((h.gridTick - from) / step);
            char c = h.velocity >= 112 ? 'X' : (h.velocity < 60 ? 'g' : 'x');
            if (h.flags & kFlagGrace) c = 'f';
            if (h.art == Articulation::Kick) c = h.limb == Limb::LeftFoot ? 'L' : 'R';
            if (row[static_cast<size_t>(col)] == '-' || c != 'f') row[static_cast<size_t>(col)] = c;
            any = true;
        }
        if (!any) continue;
        o << shortName[static_cast<int>(a)] << " |";
        for (int i = 0; i < cols; ++i) {
            o << row[static_cast<size_t>(i)];
            if ((i + 1) % perBar == 0) o << "|";
        }
        o << "\n";
    }
    return o.str();
}
}  // namespace mdm
