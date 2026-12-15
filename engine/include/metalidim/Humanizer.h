#pragma once
// Musically informed humanization: velocity shaping (metric accents, hand/foot balance,
// fatigue in long double-bass runs, correlated dynamics) and micro-timing (groove feel per
// instrument, shared tempo drift, per-limb drift and jitter that tightens in fast passages).
// It never re-orders strokes on a limb and never adds or removes notes.
#include <vector>

#include "metalidim/Params.h"
#include "metalidim/Types.h"

namespace mdm {

struct GrooveFeel {
    double kickMs = 0;     // positive = behind the grid
    double snareMs = 0;
    double cymbalMs = 0;
    double tomMs = 0;
};

struct HumanizeContext {
    HumanizeSettings settings;
    SkillLevel skill = SkillLevel::Professional;
    double bpm = 120;
    double intensity = 0.7;
    double kickConsistency = 0.85;  // genre: how flat metal kicks are
    bool leadRightFoot = true;
    GrooveFeel feel;
    uint64_t seed = 1;
};

class Humanizer {
public:
    explicit Humanizer(HumanizeContext ctx);
    // Applies to hits sorted by gridTick. Reads baseVelocity/gridTick, writes velocity/tick.
    void apply(std::vector<Hit>& hits) const;

private:
    HumanizeContext c_;
};

}  // namespace mdm
