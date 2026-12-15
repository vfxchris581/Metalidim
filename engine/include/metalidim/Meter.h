#pragma once
// Meter analysis: where the felt pulses, backbeats and strong positions are in any time signature.
#include <vector>

#include "metalidim/Types.h"

namespace mdm {

class Meter {
public:
    explicit Meter(TimeSignature ts);
    const TimeSignature& timeSig() const { return ts_; }
    Tick barTicks() const { return barTicks_; }
    const std::vector<Tick>& pulses() const { return pulses_; }      // felt beat starts within the bar
    const std::vector<Tick>& backbeats() const { return backbeats_; } // where a standard snare backbeat lands
    Tick halfTimeSnare() const { return halfTimeSnare_; }            // half-time snare position
    Tick pulseLength(size_t i) const;
    // Metric weight 0..1 of a position (1 = downbeat, lower for weaker subdivisions).
    double metricWeight(Tick posInBar) const;
    int sixteenthsPerBar() const { return static_cast<int>(barTicks_ / kSixteenth); }

private:
    TimeSignature ts_;
    Tick barTicks_;
    std::vector<Tick> pulses_;
    std::vector<Tick> backbeats_;
    Tick halfTimeSnare_ = 0;
};

}  // namespace mdm
