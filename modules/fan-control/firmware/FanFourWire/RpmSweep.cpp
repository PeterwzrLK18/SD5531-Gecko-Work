#include "RpmSweep.h"

namespace {
constexpr uint8_t kDutySteps[] = {25, 50, 75, 100};
constexpr size_t kStageCount = sizeof(kDutySteps) / sizeof(kDutySteps[0]);
}

void RpmSweep::RpmStats::add(double rpm, bool first) {
  sum += rpm;
  if (first || rpm < min) min = rpm;
  if (first || rpm > max) max = rpm;
  if (rpm == 0) ++zeroWindows;
}

void RpmSweep::start(size_t first, size_t end) {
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
  active_ = true;
  serial_.printf("test=start settle_ms=%lu samples_per_step=%u\n",
                 static_cast<unsigned long>(HardwareConfig::kRpmTestSettleMs),
                 static_cast<unsigned>(HardwareConfig::kRpmTestSampleCount));
  beginStage();
}

bool RpmSweep::cancel() {
  const bool wasActive = active_;
  active_ = false;
  return wasActive;
}

void RpmSweep::beginStage() {
  for (size_t i = first_; i < end_; ++i) {
    if (!fans_[i].setPercent(kDutySteps[stage_])) {
      serial_.printf("ERR test fan=%u cannot set PWM\n", static_cast<unsigned>(i + 1));
      finish("failed");
      return;
    }
    for (auto& stats : stats_[i]) stats = {};
  }
  stageStartedMs_ = millis();
  serial_.printf("test=step pwm=%u%%\n", static_cast<unsigned>(kDutySteps[stage_]));
}

void RpmSweep::poll(uint32_t nowMs) {
  if (!active_) return;

  const uint32_t stageAgeMs = nowMs - stageStartedMs_;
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
        stats.quiet.add(sample.rpmForPulses(sample.timing.edgesAfter2msQuiet(), ppr),
                        !stats.count);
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
  if (++stage_ == kStageCount) finish("done");
  else beginStage();
}

void RpmSweep::printStage() const {
  for (size_t i = first_; i < end_; ++i) {
    for (size_t j = 0; j < HardwareConfig::kTachInputsPerChannel; ++j) {
      const auto& stats = stats_[i][j];
      serial_.printf(
          "test_rpm pwm=%u%% fan=%u TACH_GPIO=%u samples=%u "
          "rpm_avg=%.0f rpm_min=%.0f rpm_max=%.0f zero_windows=%u "
          "quiet_2ms_avg=%.0f quiet_2ms_min=%.0f quiet_2ms_max=%.0f quiet_2ms_zero_windows=%u "
          "raw_edges_avg=%.0f under_100us_avg=%.0f\n",
          static_cast<unsigned>(kDutySteps[stage_]), static_cast<unsigned>(i + 1),
          static_cast<unsigned>(HardwareConfig::kChannels[i].tach[j].pin),
          static_cast<unsigned>(stats.count), stats.accepted.sum / stats.count,
          stats.accepted.min, stats.accepted.max, static_cast<unsigned>(stats.accepted.zeroWindows),
          stats.quiet.sum / stats.count, stats.quiet.min, stats.quiet.max,
          static_cast<unsigned>(stats.quiet.zeroWindows), double(stats.rawEdges) / stats.count,
          double(stats.shortIntervals) / stats.count);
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
}
