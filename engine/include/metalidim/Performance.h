#pragma once
// Physical performance logic: makes sure a real drummer with two hands and two feet,
// at the chosen skill level, could play every note — and fixes what they could not.
#include <string>
#include <vector>

#include "metalidim/Types.h"

namespace mdm {

struct PlayabilityIssue {
    Tick tick;
    Limb limb;
    std::string what;
};

struct PlayabilityReport {
    int duplicatesRemoved = 0;
    int limbsReassigned = 0;
    int notesDropped = 0;
    int hatsMovedToRide = 0;
    std::vector<PlayabilityIssue> issues;   // remaining problems (only from analyze(), never after enforce())
    bool playable() const { return issues.empty(); }
};

class PhysicalModel {
public:
    PhysicalModel(SkillLevel skill, const KitConfig& kit, double bpm);

    // Rewrites hits so they are physically playable (reassigns limbs, drops what cannot be played).
    // Hits flagged kFlagUser are never removed.
    PlayabilityReport enforce(std::vector<Hit>& hits) const;

    // Read-only check; uses Hit::tick (humanized) when `useHumanizedTime` is set.
    PlayabilityReport analyze(const std::vector<Hit>& hits, bool useHumanizedTime = false) const;

    double minInterval(Limb limb, const Hit& prev, const Hit& next) const;  // seconds
    static int priority(const Hit& h);
    static double piecePosition(KitPiece p);  // left-to-right position of a piece around the kit

private:
    SkillLevel skill_;
    SkillLimits lim_;
    KitConfig kit_;
    double bpm_;
};

// Assigns a limb to any hit that has Limb::None using standard metal-kit conventions.
void assignDefaultLimbs(std::vector<Hit>& hits, bool leadRightFoot);

void sortHits(std::vector<Hit>& hits);

}  // namespace mdm
