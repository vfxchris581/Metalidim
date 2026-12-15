#pragma once
#include <cmath>
#include <algorithm>
#include <set>
#include <sstream>

#include "TestFramework.h"
#include "metalidim/Analysis.h"
#include "metalidim/Song.h"

namespace th {
using namespace mdm;

inline std::string describe(const Song& song, size_t i) {
    std::ostringstream o;
    o << genreId(song.settings.genre) << " " << skillName(song.settings.skill) << " seed " << song.settings.seed << " "
      << song.settings.timeSig.num << "/" << song.settings.timeSig.den << " @" << song.bpmOf(i) << " section " << i << " ("
      << sectionTypeName(song.sections[i].type) << ": " << song.sections[i].summary << ")";
    return o.str();
}

// Every invariant a generated section must satisfy.
inline void validateSection(const Song& song, size_t i) {
    const Section& sec = song.sections[i];
    const auto& set = song.settings;
    const Tick len = song.sectionLength(i);
    CHECK_MSG(sec.generated, describe(song, i) << ": not generated");
    CHECK_MSG(!sec.hits.empty(), describe(song, i) << ": empty");
    std::set<std::pair<Tick, int>> seen;
    const auto toms = set.kit.toms();
    for (const Hit& h : sec.hits) {
        CHECK_MSG(h.gridTick >= 0 && h.gridTick < len, describe(song, i) << ": hit outside section at " << h.gridTick);
        CHECK_MSG(h.tick >= 0, describe(song, i) << ": negative tick");
        CHECK_MSG(h.velocity >= 1 && h.velocity <= 127, describe(song, i) << ": bad velocity");
        CHECK_MSG(h.limb != Limb::None, describe(song, i) << ": hit without limb");
        if (!(h.flags & kFlagGrace))
            CHECK_MSG(seen.insert({h.gridTick, static_cast<int>(h.art)}).second,
                      describe(song, i) << ": duplicate " << articulationName(h.art) << " at " << h.gridTick);
        if (h.art == Articulation::SnareGhost) CHECK_MSG(h.velocity < 60, describe(song, i) << ": loud ghost note");
        if (isTom(h.art)) CHECK_MSG(std::find(toms.begin(), toms.end(), h.art) != toms.end(),
                                    describe(song, i) << ": tom not in kit: " << articulationName(h.art));
        if (!set.kit.doublePedal && h.art == Articulation::Kick) CHECK_MSG(h.limb == Limb::RightFoot, describe(song, i) << ": left kick without double pedal");
        if (!set.kit.hasChina) CHECK(h.art != Articulation::China);
        if (!set.kit.hasStack) CHECK(h.art != Articulation::Stack);
        if (!set.kit.hasSecondCrash) CHECK(h.art != Articulation::Crash2);
    }
    // Left foot on the kick while hats are closed (no clutch) is impossible.
    if (!set.kit.hiHatClutch) {
        std::vector<Tick> lf;
        for (const Hit& h : sec.hits) if (h.art == Articulation::Kick && h.limb == Limb::LeftFoot) lf.push_back(h.gridTick);
        for (const Hit& h : sec.hits) {
            if (h.art != Articulation::HiHatClosed && h.art != Articulation::HiHatTight && h.art != Articulation::HiHatPedal) continue;
            for (Tick t : lf)
                CHECK_MSG(std::llabs(t - h.gridTick) > (h.art == Articulation::HiHatPedal ? 0 : kPPQ),
                          describe(song, i) << ": closed hi-hat while left foot plays kick at " << h.gridTick);
        }
    }
    PhysicalModel pm(set.skill, set.kit, song.bpmOf(i));
    auto grid = pm.analyze(sec.hits, false);
    CHECK_MSG(grid.playable(), describe(song, i) << ": unplayable: " << grid.issues[0].what << " at " << grid.issues[0].tick);
    auto human = pm.analyze(sec.hits, true);
    CHECK_MSG(human.playable(), describe(song, i) << ": unplayable after humanize: " << human.issues[0].what << " at " << human.issues[0].tick);
}

}  // namespace th
