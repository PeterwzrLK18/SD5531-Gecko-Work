#pragma once

#include "FanPwm.h"
#include "Tachometer.h"

class RpmSweep {
 public:
  RpmSweep(Stream& serial, FanPwm* fans, const FanTachometers* tachometers)
      : serial_(serial), fans_(fans), tachometers_(tachometers) {}

  bool active() const { return active_; }
  void start(size_t first, size_t end);
  void poll(uint32_t nowMs);
  bool cancel();

 private:
  struct RpmStats {
    double sum = 0;
    double min = 0;
    double max = 0;
    uint8_t zeroWindows = 0;

    void add(double rpm, bool first);
  };

  struct InputStats {
    RpmStats accepted;
    RpmStats quiet;
    uint32_t lastWindowEndMs = 0;
    uint64_t rawEdges = 0;
    uint64_t shortIntervals = 0;
    uint8_t count = 0;
  };

  void beginStage();
  void printStage() const;
  void finish(const char* status);

  Stream& serial_;
  FanPwm* fans_;
  const FanTachometers* tachometers_;
  InputStats stats_[HardwareConfig::kChannelCount][HardwareConfig::kTachInputsPerChannel];
  uint8_t previousDuty_[HardwareConfig::kChannelCount] = {};
  size_t first_ = 0;
  size_t end_ = 0;
  size_t stage_ = 0;
  uint32_t stageStartedMs_ = 0;
  bool active_ = false;
};
