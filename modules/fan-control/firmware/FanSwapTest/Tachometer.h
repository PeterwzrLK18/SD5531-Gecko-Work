#pragma once

#include "HardwareConfig.h"
#include "TachDiagnostics.h"

class Tachometer {
 public:
  struct EdgeTiming {
    uint32_t rawEdges = 0;
    uint32_t under100Us = 0;
    uint32_t from100Us = 0;
    uint32_t from250Us = 0;
    uint32_t from500Us = 0;
    uint32_t from1000Us = 0;
    uint32_t from2000Us = 0;
    uint32_t from5000Us = 0;

    // 台架对照：只计与前一个原始下降沿至少相隔 2 ms 的边沿。
    uint32_t edgesAfter2msQuiet() const { return from2000Us + from5000Us; }
  };

  struct Sample {
    uint32_t pulseCount = 0;
    uint32_t elapsedMs = 0;
    uint32_t endedAtMs = 0;
    EdgeTiming timing;
    TachDiagnosticWindow diagnostics;
    uint32_t medianPeriodUs = 0;
    uint8_t periodCount = 0;

    double medianRpm(uint8_t ppr) const {
      return medianPeriodUs && ppr ? 60000000.0 / (double(medianPeriodUs) * ppr) : 0;
    }

    double rpmForPulses(uint32_t pulses, uint8_t pulsesPerRevolution) const {
      return elapsedMs ? pulses * 60000.0 / (elapsedMs * pulsesPerRevolution) : 0;
    }
  };

  void begin(const HardwareConfig::TachInput& input, uint8_t ppr);
  void setExperimental(bool enabled) { experimental_ = enabled; }
  bool experimental() const { return experimental_; }
  const char* filterName() const {
    return experimental_ ? "pulse_median" :
        (legacyFilter_ == HardwareConfig::TachFilter::Quiet2ms ? "quiet_2ms" : "min_edge_100us");
  }
  bool hasReading() const {
    return sample_.elapsedMs && (experimental_ ? sample_.periodCount >= 3 :
        legacyPulses() != 0);
  }
  double selectedRpm(uint8_t ppr) const {
    return experimental_ ? sample_.medianRpm(ppr) : sample_.rpmForPulses(legacyPulses(), ppr);
  }
  void poll(uint32_t nowMs);
  const Sample& sample() const { return sample_; }

 private:
  static void ARDUINO_ISR_ATTR onChange(void* context);
  uint32_t legacyPulses() const {
    return legacyFilter_ == HardwareConfig::TachFilter::Quiet2ms ?
        sample_.timing.edgesAfter2msQuiet() : sample_.pulseCount;
  }
  uint8_t pin_ = 0;
  bool experimental_ = false;
  HardwareConfig::TachFilter legacyFilter_ = HardwareConfig::TachFilter::MinEdge100us;
  TachDiagnostics diagnostics_;

  portMUX_TYPE lock_ = portMUX_INITIALIZER_UNLOCKED;
  EdgeTiming timing_;
  uint32_t lastRawEdgeUs_ = 0;
  bool seenRawEdge_ = false;
  uint32_t pulseCount_ = 0;
  uint32_t lastEdgeUs_ = 0;
  bool seenEdge_ = false;
  uint32_t lastCount_ = 0;
  uint32_t lastSampleMs_ = 0;
  Sample sample_;
};

using FanTachometers = Tachometer[HardwareConfig::kTachInputsPerChannel];
