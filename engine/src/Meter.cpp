#include "metalidim/Meter.h"

#include <cmath>
#include <cstdlib>

namespace mdm {

namespace {
// Split `n` units into groups of 2 and 3 (e.g. 7 → 2+2+3, 5 → 3+2, 11 → 2+2+2+2+3).
std::vector<int> groupTwosAndThrees(int n) {
    std::vector<int> g;
    if (n <= 3) { g.push_back(n); return g; }
    if (n == 5) return {3, 2};
    int rem = n;
    while (rem > 0) {
        if (rem == 3) { g.push_back(3); rem = 0; }
        else if (rem == 4) { g.push_back(2); g.push_back(2); rem = 0; }
        else { g.push_back(2); rem -= 2; }
    }
    return g;
}
}  // namespace

Meter::Meter(TimeSignature ts) : ts_(ts), barTicks_(ts.ticksPerBar()) {
    if (ts_.num < 1) ts_.num = 1;
    const Tick unit = ts_.ticksPerBeatUnit();
    if (ts_.den <= 4) {
        // x/4 and x/2: a pulse on every quarter note.
        for (Tick t = 0; t < barTicks_; t += kPPQ) pulses_.push_back(t);
    } else if (ts_.isCompound()) {
        for (Tick t = 0; t < barTicks_; t += unit * 3) pulses_.push_back(t);
    } else {
        // Odd /8, /16 meters: group units in twos and threes.
        Tick t = 0;
        for (int g : groupTwosAndThrees(ts_.num)) { pulses_.push_back(t); t += unit * g; }
    }
    const size_t n = pulses_.size();
    if (n == 1) {
        backbeats_.push_back(barTicks_ / 2 / kSixteenth * kSixteenth);
    } else {
        for (size_t i = 1; i < n; i += 2) backbeats_.push_back(pulses_[i]);
    }
    // Half-time snare: the pulse closest to the middle of the bar (beat 3 in 4/4).
    Tick best = pulses_.front();
    for (Tick p : pulses_)
        if (p > 0 && std::llabs(p - barTicks_ / 2) < std::llabs(best - barTicks_ / 2)) best = p;
    if (best == 0) best = backbeats_.front();
    halfTimeSnare_ = best;
}

Tick Meter::pulseLength(size_t i) const {
    if (i + 1 < pulses_.size()) return pulses_[i + 1] - pulses_[i];
    return barTicks_ - pulses_[i];
}

double Meter::metricWeight(Tick pos) const {
    if (pos == 0) return 1.0;
    for (size_t i = 0; i < pulses_.size(); ++i) {
        if (pos == pulses_[i]) return (i % 2 == 0) ? 0.8 : 0.7;
    }
    if (pos % kEighth == 0) return 0.5;
    if (pos % kSixteenth == 0) return 0.35;
    return 0.25;  // triplets / 32nds
}

}  // namespace mdm
