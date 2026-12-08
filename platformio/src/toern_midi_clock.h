#pragma once

#include <cmath>
#include <cstdint>

namespace toern_midi {
// One timestamp per F8. Rolling windows count elapsed intervals, not endpoints.
// Short acquisition, then a quarter-note window to reject UART/parser jitter.
class ClockFollower {
 public:
  void reset() { *this = ClockFollower(); }
  bool tick(uint32_t now) {
    if (count_) {
      const uint32_t gap = now - last_;
      if (gap > 2000000u) reset();
      else if (gap > 93750u || gap < 2000u ||
               (period_ && !reacquiring_ &&
                (gap > period_ * 1.75 || gap < period_ * 0.25))) {
        // A stop, missing pulse or batched timestamp is not a tempo sample.
        // Retain the last useful tempo while acquiring a fresh interval window.
        index_ = count_ = updateTicks_ = steadyTicks_ = 0;
        stable_ = false;
        reacquiring_ = true;
      }
    }
    last_ = now;
    const unsigned shortIntervals = count_ < 24 ? count_ : 24;
    const unsigned longIntervals = count_ < 48 ? count_ : 48;
    const uint32_t firstShort = times_[(index_ + 49 - shortIntervals) % 49];
    const uint32_t firstLong = times_[(index_ + 49 - longIntervals) % 49];
    times_[index_] = now;
    index_ = (index_ + 1) % 49;
    if (count_ < 48) ++count_;
    if (steadyTicks_ < 48) ++steadyTicks_;
    if (shortIntervals < 6 || (period_ && ++updateTicks_ < 6)) return false;
    updateTicks_ = 0;
    double measuredShort = double(uint32_t(now - firstShort)) / shortIntervals;
    // Reject implausible windows without substituting an arbitrary tempo.
    if (measuredShort < 0.98 * 60000000.0 / (300.0 * 24.0) ||
        measuredShort > 1.02 * 60000000.0 / (40.0 * 24.0)) {
      stable_ = false;
      steadyTicks_ = 0;
      return false;
    }
    const double minPeriod = 60000000.0 / (300.0 * 24.0);
    const double maxPeriod = 60000000.0 / (40.0 * 24.0);
    measuredShort = std::fmax(minPeriod, std::fmin(maxPeriod, measuredShort));
    reacquiring_ = false;
    if (!period_) period_ = measuredShort;
    const double relative = std::fabs(measuredShort - period_) / period_;
    // Track deliberate tempo changes quickly on the 24-clock window; once
    // steady for 48 clocks (2 beats), average over 48 clocks with stronger
    // damping so +/-1 ms USB/MIDI clock jitter does not wobble the readout.
    if (relative > 0.005) {
      steadyTicks_ = 0;
      period_ += (measuredShort - period_) * 0.75;
    } else if (longIntervals == 48 && steadyTicks_ >= 48) {
      double measuredLong = double(uint32_t(now - firstLong)) / 48.0;
      measuredLong = std::fmax(minPeriod, std::fmin(maxPeriod, measuredLong));
      period_ += (measuredLong - period_) * (stable_ ? 0.10 : 0.35);
    } else {
      period_ += (measuredShort - period_) * 0.5;
    }
    // Acquire tightly; tolerate modest endpoint jitter once locked. Missing
    // clocks and implausible windows still clear lock immediately.
    stable_ = shortIntervals == 24 && relative < (stable_ ? 0.015 : 0.005);
    const double tenths = 600000000.0 / (period_ * 24.0);
    if (!shownTenths_ || std::fabs(tenths - shownTenths_) >= 0.65) {
      shownTenths_ = (int)std::lround(tenths);
    }
    return true;
  }
  bool ready() const { return period_ > 0.0; }
  bool stable(uint32_t now) const {
    return stable_ && uint32_t(now - last_) < 500000u;
  }
  double stepUs() const { return period_ * 6.0; }
  float bpm() const { return float(60000000.0 / (period_ * 24.0)); }
  float displayBpm() const {
    return shownTenths_ ? float(shownTenths_) * 0.1f : bpm();
  }

  // Slew the timer toward the nearest external sixteenth boundary. Modulo
  // handles callbacks immediately before/after the corresponding timer ISR.
  // Keep display tempo independent of this temporary phase correction.
  double correctedStepUs(uint32_t clockUs, uint32_t stepUs,
                         uint32_t delayUs) const {
    const double base = this->stepUs();
    double error = double(int32_t(clockUs + delayUs - stepUs));
    error -= std::round(error / base) * base;
    const double limit = base * 0.05;
    const double correction = std::fmax(-limit, std::fmin(limit, error * 0.25));
    return base + correction;
  }

 private:
  uint32_t times_[49] = {};
  uint32_t last_ = 0;
  unsigned index_ = 0, count_ = 0, updateTicks_ = 0, steadyTicks_ = 0;
  double period_ = 0.0;
  int shownTenths_ = 0;
  bool stable_ = false, reacquiring_ = false;
};
}  // namespace toern_midi
