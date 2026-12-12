#include "RpmSweep.h"

namespace {
constexpr uint8_t kDutySteps[] = {25, 50, 75, 100};
// 先检查全速读数，再用相同的板端 PWM 组合比较交换前后两只实体风扇。
constexpr uint8_t kSwapSteps[][HardwareConfig::kChannelCount] = {
    {100, 100}, {25, 25}, {0, 25}, {25, 0}, {50, 50},
};
}

void RpmSweep::RpmStats::add(double rpm, bool first) {
  sum += rpm;
  if (first || rpm < min) min = rpm;
  if (first || rpm > max) max = rpm;
  if (rpm == 0) ++zeroWindows;
}

void RpmSweep::start(size_t first, size_t end) {
  startRun(first, end, nullptr);
}

void RpmSweep::startSwap(bool after) {
  startRun(0, HardwareConfig::kChannelCount, after ? "after" : "before");
}

void RpmSweep::startRun(size_t first, size_t end, const char* swapPhase) {
  for (size_t i = first; i < end; ++i) {
    if (!fans_[i].ready()) {
      serial_.printf("ERR test fan=%u PWM unavailable\n", static_cast<unsigned>(i + 1));
      return;
    }
    previousDuty_[i] = fans_[i].percent();
  }
  first_ = first;
  end_ = end;
  stage_ = 0;
  swapPhase_ = swapPhase;
  active_ = true;
  if (swapPhase_) serial_.printf("swap=%s event=start\n", swapPhase_);
  serial_.printf("test=start settle_ms=%lu samples_per_step=%u\n",
                 static_cast<unsigned long>(HardwareConfig::kRpmTestSettleMs),
                 static_cast<unsigned>(HardwareConfig::kRpmTestSampleCount));
  beginStage();
}

bool RpmSweep::cancel() {
  const bool wasActive = active_;
  if (wasActive && swapPhase_) serial_.printf("swap=%s event=cancelled\n", swapPhase_);
  active_ = false;
  return wasActive;
}

uint8_t RpmSweep::stageDuty(size_t fan) const {
  return swapPhase_ ? kSwapSteps[stage_][fan] : kDutySteps[stage_];
}

void RpmSweep::beginStage() {
  for (size_t i = first_; i < end_; ++i) {
    if (!fans_[i].setPercent(stageDuty(i))) {
      serial_.printf("ERR test fan=%u cannot set PWM\n", static_cast<unsigned>(i + 1));
      finish("failed");
      return;
    }
    for (auto& stats : stats_[i]) stats = {};
  }
  stageStartedMs_ = millis();
  if (swapPhase_) {
    serial_.printf("swap=%s step=%u pwm1=%u%% pwm2=%u%%\n", swapPhase_, unsigned(stage_ + 1),
                   unsigned(stageDuty(0)), unsigned(stageDuty(1)));
  } else {
    serial_.printf("test=step pwm=%u%%\n", unsigned(stageDuty(first_)));
  }
}

void RpmSweep::poll(uint32_t nowMs) {
  if (!active_) return;

  const uint32_t stageAgeMs = nowMs - stageStartedMs_;
  if (swapPhase_ && stageAgeMs > HardwareConfig::kRpmTestSettleMs +
                                     (HardwareConfig::kRpmTestSampleCount + 5) *
                                         HardwareConfig::kTachSampleMs) {
    serial_.println("ERR swap sample timeout");
    finish("failed");
    return;
  }
  bool stageComplete = true;
  for (size_t i = first_; i < end_; ++i) {
    const auto ppr = HardwareConfig::kChannels[i].pulsesPerRevolution;
    for (size_t j = 0; j < HardwareConfig::kTachInputsPerChannel; ++j) {
      auto& stats = stats_[i][j];
      if (stats.count == HardwareConfig::kRpmTestSampleCount) continue;

      const auto& sample = tachometers_[i][j].sample();
      const uint32_t ageAtEndMs = sample.endedAtMs - stageStartedMs_;
      // 只计完整位于等待期之后的窗口，每个输入的同一窗口只读一次。
      if (sample.elapsedMs && ageAtEndMs <= stageAgeMs &&
          ageAtEndMs >= HardwareConfig::kRpmTestSettleMs + sample.elapsedMs &&
          (!stats.count || sample.endedAtMs != stats.lastWindowEndMs)) {
        stats.accepted.add(sample.rpmForPulses(sample.pulseCount, ppr), !stats.count);
        const auto quietPulses = sample.timing.edgesAfter2msQuiet();
        stats.quiet.add(sample.rpmForPulses(quietPulses, ppr), !stats.count);
        stats.quietPulses += quietPulses;
        if (sample.periodCount >= 3) {
          stats.median.add(sample.medianRpm(ppr), !stats.medianValid);
          ++stats.medianValid;
        }
        stats.rejectedWidth += sample.diagnostics.rejectedWidth;
        stats.rejectedPeriod += sample.diagnostics.rejectedPeriod;
        stats.risingEvents += sample.diagnostics.rising;
        stats.fallingEvents += sample.diagnostics.falling;
        stats.incompleteEvents += sample.diagnostics.incomplete;
        stats.rawEdges += sample.timing.rawEdges;
        stats.shortIntervals += sample.timing.under100Us;
        stats.lastWindowEndMs = sample.endedAtMs;
        ++stats.count;
      }
      if (stats.count < HardwareConfig::kRpmTestSampleCount) stageComplete = false;
    }
  }

  if (!stageComplete) return;
  printStage();
  const size_t stageCount = swapPhase_ ? sizeof(kSwapSteps) / sizeof(kSwapSteps[0])
                                      : sizeof(kDutySteps) / sizeof(kDutySteps[0]);
  if (++stage_ == stageCount) finish("done");
  else beginStage();
}

void RpmSweep::printStage() const {
  for (size_t i = first_; i < end_; ++i) {
    for (size_t j = 0; j < HardwareConfig::kTachInputsPerChannel; ++j) {
      const auto& stats = stats_[i][j];
      if (swapPhase_) {
        serial_.printf("swap=%s step=%u pwm1=%u%% pwm2=%u%% TACH_GPIO=%u "
                       "quiet_2ms_pulses_avg=%.1f ppr=%u "
                       "rising_avg=%.1f falling_avg=%.1f incomplete_avg=%.1f\n",
                       swapPhase_, unsigned(stage_ + 1), unsigned(stageDuty(0)),
                       unsigned(stageDuty(1)), unsigned(HardwareConfig::kChannels[i].tach[j].pin),
                       double(stats.quietPulses) / stats.count,
                       unsigned(HardwareConfig::kChannels[i].pulsesPerRevolution),
                       double(stats.risingEvents) / stats.count,
                       double(stats.fallingEvents) / stats.count,
                       double(stats.incompleteEvents) / stats.count);
      }
      serial_.printf(
          "test_rpm pwm=%u%% fan=%u TACH_GPIO=%u samples=%u "
          "rpm_avg=%.0f rpm_min=%.0f rpm_max=%.0f zero_windows=%u "
          "quiet_2ms_avg=%.0f quiet_2ms_min=%.0f quiet_2ms_max=%.0f quiet_2ms_zero_windows=%u "
          "raw_edges_avg=%.0f under_100us_avg=%.0f\n",
          static_cast<unsigned>(stageDuty(i)), static_cast<unsigned>(i + 1),
          static_cast<unsigned>(HardwareConfig::kChannels[i].tach[j].pin),
          static_cast<unsigned>(stats.count), stats.accepted.sum / stats.count,
          stats.accepted.min, stats.accepted.max, static_cast<unsigned>(stats.accepted.zeroWindows),
          stats.quiet.sum / stats.count, stats.quiet.min, stats.quiet.max,
          static_cast<unsigned>(stats.quiet.zeroWindows), double(stats.rawEdges) / stats.count,
          double(stats.shortIntervals) / stats.count);
      serial_.printf("test_median pwm=%u%% fan=%u TACH_GPIO=%u valid_windows=%u/%u "
                     "rejected_width=%llu rejected_period=%llu",
                     unsigned(stageDuty(i)), unsigned(i + 1),
                     unsigned(HardwareConfig::kChannels[i].tach[j].pin),
                     unsigned(stats.medianValid), unsigned(stats.count),
                     (unsigned long long)stats.rejectedWidth,
                     (unsigned long long)stats.rejectedPeriod);
      if (stats.medianValid) {
        serial_.printf(" median_rpm_avg=%.0f min=%.0f max=%.0f\n",
                       stats.median.sum / stats.medianValid, stats.median.min, stats.median.max);
      } else serial_.println(" median_rpm=unavailable");
    }
  }
}

void RpmSweep::finish(const char* status) {
  active_ = false;
  bool restored = true;
  for (size_t i = first_; i < end_; ++i) {
    if (!fans_[i].setPercent(previousDuty_[i])) {
      serial_.printf("ERR test fan=%u cannot restore PWM\n", static_cast<unsigned>(i + 1));
      restored = false;
    }
  }
  serial_.printf("test=%s pwm_restored=%s\n", status, restored ? "yes" : "no");
  if (swapPhase_) {
    serial_.printf("swap=%s event=%s pwm_restored=%s\n", swapPhase_, status,
                   restored ? "yes" : "no");
  }
}
