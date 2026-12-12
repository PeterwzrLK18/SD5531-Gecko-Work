#pragma once
#include <stdint.h>
#include <Arduino.h>

// Experimental pulse qualification. All timestamps are monotonic uint32 micros.
struct TachWidthStats {
  uint32_t count = 0, minUs = 0, maxUs = 0;
  uint64_t sumUs = 0;
  void ARDUINO_ISR_ATTR add(uint32_t value) {
    if (!count || value < minUs) minUs = value;
    if (!count || value > maxUs) maxUs = value;
    ++count;
    sumUs += value;
  }
};

struct TachDiagnosticWindow {
  uint32_t rising = 0, falling = 0, qualified = 0;
  uint32_t rejectedWidth = 0, rejectedPeriod = 0, incomplete = 0;
  TachWidthStats high, low, period;
};

class TachDiagnostics {
 public:
  static constexpr uint8_t kMedianSize = 5;
  void configure(uint32_t minWidthUs, uint32_t minPeriodUs, uint32_t timeoutUs) {
    minWidthUs_ = minWidthUs;
    minPeriodUs_ = minPeriodUs;
    timeoutUs_ = timeoutUs;
  }

  // Called for each CHANGE, under Tachometer's lock. Widths are raw digitized
  // intervals, not analog measurements. First partial level is never counted.
  void ARDUINO_ISR_ATTR edge(uint32_t now, bool high) {
    expire(now);
    if (high) ++window.rising; else ++window.falling;
    if (!seen_ || high == lastHigh_) {
      if (seen_) ++window.incomplete;
      seen_ = true;
      lastHigh_ = high;
      lastEdge_ = now;
      haveHigh_ = false;
      return;
    }
    const uint32_t width = now - lastEdge_;
    lastHigh_ = high;
    lastEdge_ = now;
    if (!high) {
      window.high.add(width);
      previousHigh_ = width;
      haveHigh_ = true;
      fallingAt_ = now;
      return;
    }
    window.low.add(width);
    if (!haveHigh_) {
      ++window.incomplete;
      return;
    }
    haveHigh_ = false;
    if (width < minWidthUs_ || previousHigh_ < minWidthUs_) {
      ++window.rejectedWidth;
      return;
    }
    if (anchored_) {
      const uint32_t period = fallingAt_ - anchor_;
      // Track the previous width-qualified candidate, not the last accepted
      // pulse: otherwise a sustained over-speed train aliases to half speed.
      anchor_ = fallingAt_;
      if (period < minPeriodUs_) {
        ++window.rejectedPeriod;
        if (++shortRun_ >= 2) {
          shortRun_ = 2;
          periodCount = 0;
          next_ = 0;
        }
        return;  // Does not refresh the last-qualified timestamp.
      }
      shortRun_ = 0;
      if (period >= timeoutUs_) {
        periodCount = 0;
        next_ = 0;
      } else {
        window.period.add(period);
        periods[next_] = period;
        if (++next_ == kMedianSize) next_ = 0;
        if (periodCount < kMedianSize) ++periodCount;
      }
    }
    ++window.qualified;
    anchor_ = fallingAt_;
    lastQualified_ = now;
    anchored_ = true;
  }

  void ARDUINO_ISR_ATTR expire(uint32_t now) {
    if (anchored_ && now - lastQualified_ >= timeoutUs_) {
      periodCount = 0;
      next_ = 0;
    }
    if (anchored_ && now - anchor_ >= timeoutUs_) {
      anchored_ = false;
      shortRun_ = 0;
    }
    if (seen_ && now - lastEdge_ >= timeoutUs_) {
      seen_ = false;
      haveHigh_ = false;
    }
  }

  TachDiagnosticWindow window;
  uint32_t periods[kMedianSize] = {};
  uint8_t periodCount = 0;

  static uint32_t median(uint32_t* values, uint8_t count) {
    if (!count || count > kMedianSize) return 0;
    for (uint8_t i = 1; i < count; ++i) {
      uint32_t value = values[i];
      uint8_t j = i;
      while (j && values[j-1] > value) {
        values[j] = values[j-1];
        --j;
      }
      values[j] = value;
    }
    return count % 2 ? values[count/2] :
        values[count/2-1] + (values[count/2] - values[count/2-1])/2;
  }

 private:
  uint32_t minWidthUs_ = 200, minPeriodUs_ = 3750, timeoutUs_ = 1000000;
  uint32_t lastEdge_ = 0, previousHigh_ = 0, fallingAt_ = 0;
  uint32_t anchor_ = 0, lastQualified_ = 0;
  uint8_t next_ = 0, shortRun_ = 0;
  bool seen_ = false, lastHigh_ = false, haveHigh_ = false, anchored_ = false;
};
