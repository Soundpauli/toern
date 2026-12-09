#pragma once

#include <cmath>
#include <cstdint>

namespace toern_midi {
// One timestamp per F8. Rolling windows count elapsed intervals, not endpoints.
// Short acquisition, then a quarter-note window to reject UART/parser jitter.
class ClockFollower {
 public:
  void reset() { *this = ClockFollower(); }
  void onTransportBoundary() {
    if (!period_) return;
    // External gear often resets its clock divider phase on Start/Continue/Stop
    // and may jitter the first few pulses while starting playback. Discard the
    // cross-boundary interval and skip 3 settling clocks while keeping the
    // locked period, timer step and display readout intact.
    index_ = count_ = updateTicks_ = steadyTicks_ = outlierSkips_ = 0;
    reacquiring_ = true;
    freeReacquire_ = false;
    settleSkip_ = 3;
  }
  bool tick(uint32_t now) {
    if (hasLast_ && uint32_t(now - last_) > 2000000u) {
      reset();
    }
    if (settleSkip_) {
      last_ = now;
      hasLast_ = true;
      --settleSkip_;
      return false;
    }
    if (count_) {
      const uint32_t gap = now - last_;
      if (gap < 2000u) {
        // Same-ISR FIFO batch or glitch: ignore without wiping the window.
        return false;
      } else if (gap > 93750u) {
        // Stopped clock: keep tempo, start a fresh interval window.
        index_ = count_ = updateTicks_ = steadyTicks_ = outlierSkips_ = 0;
        stable_ = false;
        reacquiring_ = true;
        freeReacquire_ = false;
      } else if (period_ &&
                 (gap > period_ * 1.75 || gap < period_ * 0.25)) {
        if (reacquiring_ && !freeReacquire_) {
          // Fat first post-Start pulse, or a real post-Stop tempo change.
          // Skip outliers against the retained period; after several misses
          // free the window so a new tempo can still be acquired.
          if (++outlierSkips_ >= 6) {
            index_ = count_ = updateTicks_ = steadyTicks_ = outlierSkips_ = 0;
            freeReacquire_ = true;
          } else {
            last_ = now;
            hasLast_ = true;
            return false;
          }
        } else if (!reacquiring_) {
          index_ = count_ = updateTicks_ = steadyTicks_ = outlierSkips_ = 0;
          stable_ = false;
          reacquiring_ = true;
          freeReacquire_ = false;
        }
      }
    }
    last_ = now;
    hasLast_ = true;
    const unsigned shortIntervals = count_ < 24 ? count_ : 24;
    const unsigned longIntervals = count_ < 48 ? count_ : 48;
    const uint32_t firstShort = times_[(index_ + 49 - shortIntervals) % 49];
    const uint32_t firstLong = times_[(index_ + 49 - longIntervals) % 49];
    times_[index_] = now;
    index_ = (index_ + 1) % 49;
    if (count_ < 48) ++count_;
    if (steadyTicks_ < 48) ++steadyTicks_;
    // After a retained-tempo gap or transport boundary, wait for a full
    // quarter-note before moving period_/display. Cold start still uses 6.
    const unsigned needIntervals =
        (reacquiring_ && period_ && shownTenths_) ? 24u : 6u;
    if (shortIntervals < needIntervals || (period_ && ++updateTicks_ < 6)) {
      return false;
    }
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
    const bool wasReacquiring = reacquiring_;
    double relative = 0.0;
    if (!period_) {
      period_ = measuredShort;
      reacquiring_ = false;
      freeReacquire_ = false;
      outlierSkips_ = 0;
    } else if (reacquiring_) {
      // Commit the post-gap window in one step so Start glitches cannot slew
      // the displayed tempo through intermediate wrong values.
      relative = std::fabs(measuredShort - period_) / period_;
      period_ = measuredShort;
      reacquiring_ = false;
      freeReacquire_ = false;
      outlierSkips_ = 0;
      steadyTicks_ = 0;
    } else {
      relative = std::fabs(measuredShort - period_) / period_;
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
    }
    // Acquire tightly; tolerate modest endpoint jitter once locked. Missing
    // clocks and implausible windows still clear lock immediately.
    stable_ = shortIntervals == 24 && relative < (stable_ ? 0.015 : 0.005);
    const double tenths = 600000000.0 / (period_ * 24.0);
    // Freeze the menu readout across reacquire. Cold start and live tracking
    // keep the usual tenths hysteresis; a post-gap commit only moves the
    // readout when the new window disagrees with the frozen tempo.
    if (!shownTenths_) {
      shownTenths_ = (int)std::lround(tenths);
    } else if (wasReacquiring) {
      if (relative >= 0.005 && std::fabs(tenths - shownTenths_) >= 0.65)
        shownTenths_ = (int)std::lround(tenths);
    } else if (std::fabs(tenths - shownTenths_) >= 0.65) {
      shownTenths_ = (int)std::lround(tenths);
    }
    return true;
  }
  bool ready() const { return period_ > 0.0; }
  bool stable(uint32_t now) const {
    return stable_ && hasLast_ && uint32_t(now - last_) < 500000u;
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
  unsigned outlierSkips_ = 0, settleSkip_ = 0;
  double period_ = 0.0;
  int shownTenths_ = 0;
  bool hasLast_ = false, stable_ = false;
  bool reacquiring_ = false, freeReacquire_ = false;
};
}  // namespace toern_midi
