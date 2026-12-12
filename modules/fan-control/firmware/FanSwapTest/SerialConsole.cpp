#include "SerialConsole.h"

#include <cstring>
#include <esp_system.h>

namespace {
bool parsePercent(const char* text, uint8_t& percent) {
  if (!text || *text == '\0') return false;
  unsigned int value = 0;
  for (const char* p = text; *p; ++p) {
    if (*p < '0' || *p > '9') return false;
    value = value * 10 + (*p - '0');
    if (value > 100) return false;
  }
  percent = static_cast<uint8_t>(value);
  return true;
}
}

void SerialConsole::begin() {
  serial_.print("Four-wire fan controller | GPIO");
  for (size_t i = 0; i < HardwareConfig::kChannelCount; ++i) {
    serial_.printf("%s%u", i == 0 ? "" : "/",
                   static_cast<unsigned>(HardwareConfig::kChannels[i].pwmPin));
  }
  serial_.print(" PWM, ");
  for (size_t i = 0; i < HardwareConfig::kChannelCount; ++i) {
    serial_.printf("%sGPIO", i == 0 ? "" : " + ");
    for (size_t j = 0; j < HardwareConfig::kTachInputsPerChannel; ++j) {
      serial_.printf("%s%u", j == 0 ? "" : "/",
                     static_cast<unsigned>(HardwareConfig::kChannels[i].tach[j].pin));
    }
  }
  serial_.print(" TACH | pwm_driver=non_inverting\n");
  serial_.printf("reset_reason=%d startup_pwm=%u%% fan_12v=unmonitored\n",
                 static_cast<int>(esp_reset_reason()),
                 static_cast<unsigned>(HardwareConfig::kStartupPercent));
  printHelp();
  printStatus();
}

void SerialConsole::poll(uint32_t nowMs) {
  if ((length_ || overflow_ || discardLine_) &&
      nowMs - lastInputMs_ >= HardwareConfig::kCommandTimeoutMs) {
    if (!discardLine_) serial_.println("ERR incomplete command");
    resetInput();
  }
  // 即使串口持续收到数据，loop 仍有机会采样 TACH。
  for (size_t i = 0; i < sizeof(buffer_) && serial_.available(); ++i) {
    const int value = serial_.read();
    if (value < 0) break;
    consume(static_cast<char>(value), nowMs);
  }
}

void SerialConsole::consume(char ch, uint32_t nowMs) {
  lastInputMs_ = nowMs;
  if (ch == '!') {
    const bool testCancelled = rpmSweep_.cancel();
    resetInput();
    discardLine_ = true;
    setDuty(0, HardwareConfig::kChannelCount, 0);
    if (testCancelled) serial_.println("test=cancelled pwm_zero_requested");
    return;
  }
  if (ch == '\r' || ch == '\n') {
    if (overflow_) serial_.println("ERR command too long");
    if (!discardLine_ && !overflow_ && length_) execute();
    resetInput();
    return;
  }
  if (discardLine_ || overflow_) return;
  if (length_ == sizeof(buffer_) - 1 || ch == '\0') {
    overflow_ = true;
    return;
  }
  buffer_[length_++] = ch;
}

void SerialConsole::execute() {
  buffer_[length_] = '\0';
  char* rest = nullptr;
  const char* command = strtok_r(buffer_, " \t", &rest);
  if (!command) return;
  const char* target = strtok_r(nullptr, " \t", &rest);
  if (!target && strcmp(command, "?") == 0) {
    printStatus();
    return;
  }
  if (!target && strcmp(command, "tach") == 0) {
    for (size_t i = 0; i < HardwareConfig::kChannelCount; ++i) {
      for (size_t j = 0; j < HardwareConfig::kTachInputsPerChannel; ++j) {
        printTachTiming(i, j);
      }
    }
    return;
  }
  if (!target && strcmp(command, "help") == 0) {
    printHelp();
    return;
  }

  if (strcmp(command, "filter") == 0) {
    const char* mode = strtok_r(nullptr, " \t", &rest);
    if (!target || !mode || strtok_r(nullptr, " \t", &rest) ||
        (strcmp(mode, "legacy") && strcmp(mode, "median"))) {
      serial_.println("ERR filter <0|1> <legacy|median>");
      return;
    }
    if (rpmSweep_.active()) {
      serial_.println("ERR test running; wait or cancel with !");
      return;
    }
    for (size_t i = 0; i < HardwareConfig::kChannelCount; ++i) {
      for (size_t j = 0; j < HardwareConfig::kTachInputsPerChannel; ++j) {
        char pin[4];
        snprintf(pin, sizeof(pin), "%u", unsigned(HardwareConfig::kChannels[i].tach[j].pin));
        if (strcmp(target, pin)) continue;
        auto& tach = tachometers_[i][j];
        tach.setExperimental(strcmp(mode, "median") == 0);
        serial_.printf("GPIO%s filter=%s (RAM only)\n", pin, tach.filterName());
        return;
      }
    }
    serial_.println("ERR unknown TACH GPIO");
    return;
  }

  const char* duty = strtok_r(nullptr, " \t", &rest);
  if (strcmp(command, "swap") == 0) {
    if (!target || duty || (strcmp(target, "before") && strcmp(target, "after"))) {
      serial_.println("ERR swap <before|after>");
    } else if (rpmSweep_.active()) {
      serial_.println("ERR test running; send ! to cancel");
    } else {
      rpmSweep_.startSwap(strcmp(target, "after") == 0);
    }
    return;
  }
  const bool isTest = strcmp(command, "test") == 0;
  const bool isPwm = strcmp(command, "p") == 0;
  uint8_t percent = 0;
  if (!target || !(isTest || isPwm) || (isTest && duty) ||
      (isPwm && (!parsePercent(duty, percent) || strtok_r(nullptr, " \t", &rest)))) {
    serial_.println("ERR expected p <1|2|all> <0..100>, test <1|2|all>, ?, tach, or help");
    return;
  }
  if (rpmSweep_.active()) {
    serial_.println("ERR test running; send ! to cancel");
    return;
  }
  size_t first = 0;
  size_t end = HardwareConfig::kChannelCount;
  if (strcmp(target, "all") != 0) {
    if (target[0] < '1' || target[0] > '9' || target[1] != '\0' ||
        static_cast<size_t>(target[0] - '1') >= end) {
      serial_.println("ERR fan channel is unavailable");
      return;
    }
    first = target[0] - '1';
    end = first + 1;
  }
  if (isTest) rpmSweep_.start(first, end);
  else setDuty(first, end, percent);
}

void SerialConsole::printHelp() const {
  serial_.println("p <1|2|all> <0..100>  fan-pin high duty in %");
  serial_.println("test <1|2|all>  measure RPM at 25%, 50%, 75%, 100%");
  serial_.println("swap <before|after>  run fan swap comparison");
  serial_.println("? status | tach edge intervals | ! request 0% on all channels | help");
  serial_.println("filter <0|1> <legacy|median>  temporary filter selection");
  serial_.println("tach shows legacy and experimental diagnostics in parallel");
  serial_.println("0% is a speed command; verify physical stop on your fan.");
}

void SerialConsole::printStatus() const {
  for (size_t index = 0; index < HardwareConfig::kChannelCount; ++index) {
    printFan(index);
  }
}

void SerialConsole::printTachTiming(size_t fanIndex, size_t tachIndex) const {
  const auto& wiring = HardwareConfig::kChannels[fanIndex];
  const auto& sample = tachometers_[fanIndex][tachIndex].sample();
  serial_.printf("fan=%u TACH_GPIO=%u ", static_cast<unsigned>(fanIndex + 1),
                 static_cast<unsigned>(wiring.tach[tachIndex].pin));
  if (!sample.elapsedMs) {
    serial_.println("tach=waiting_for_sample");
    return;
  }
  const auto& timing = sample.timing;
  const uint32_t quietPulses = timing.edgesAfter2msQuiet();
  serial_.printf("window_ms=%lu raw_edges=%lu accepted_pulses=%lu "
                 "interval_us: <100=%lu 100-249=%lu 250-499=%lu 500-999=%lu "
                 "1000-1999=%lu 2000-4999=%lu >=5000=%lu "
                 "quiet_2ms_pulses=%lu quiet_2ms_rpm=%.0f\n",
                 static_cast<unsigned long>(sample.elapsedMs),
                 static_cast<unsigned long>(timing.rawEdges),
                 static_cast<unsigned long>(sample.pulseCount),
                 static_cast<unsigned long>(timing.under100Us),
                 static_cast<unsigned long>(timing.from100Us),
                 static_cast<unsigned long>(timing.from250Us),
                 static_cast<unsigned long>(timing.from500Us),
                 static_cast<unsigned long>(timing.from1000Us),
                 static_cast<unsigned long>(timing.from2000Us),
                 static_cast<unsigned long>(timing.from5000Us),
                 static_cast<unsigned long>(quietPulses),
                 sample.rpmForPulses(quietPulses, wiring.pulsesPerRevolution));
  const auto& d = sample.diagnostics;
  serial_.printf("  filter=%s rising=%lu falling=%lu qualified=%lu reject_width=%lu "
                 "reject_period=%lu incomplete=%lu median_period_us=%lu periods=%u ",
                 tachometers_[fanIndex][tachIndex].filterName(),
                 (unsigned long)d.rising, (unsigned long)d.falling,
                 (unsigned long)d.qualified, (unsigned long)d.rejectedWidth,
                 (unsigned long)d.rejectedPeriod, (unsigned long)d.incomplete,
                 (unsigned long)sample.medianPeriodUs, unsigned(sample.periodCount));
  if (sample.periodCount >= 3) serial_.printf("median_rpm=%.0f\n", sample.medianRpm(wiring.pulsesPerRevolution));
  else serial_.println("median_rpm=unavailable");
  auto printWidths = [this](const char* name, const TachWidthStats& w) {
    if (!w.count) { serial_.printf("  %s_us=unavailable\n", name); return; }
    serial_.printf("  %s_us count=%lu min=%lu mean=%.1f max=%lu\n", name,
                   (unsigned long)w.count, (unsigned long)w.minUs,
                   double(w.sumUs) / w.count, (unsigned long)w.maxUs);
  };
  printWidths("high", d.high);
  printWidths("low", d.low);
  printWidths("accepted_period", d.period);
}

void SerialConsole::printFan(size_t index) const {
  for (size_t j = 0; j < HardwareConfig::kTachInputsPerChannel; ++j) {
    printFanTach(index, j);
  }
}

void SerialConsole::printFanTach(size_t fanIndex, size_t tachIndex) const {
  const auto& wiring = HardwareConfig::kChannels[fanIndex];
  const auto& fan = fans_[fanIndex];
  const auto& tach = tachometers_[fanIndex][tachIndex];
  serial_.printf("fan=%u PWM_GPIO=%u TACH_GPIO=%u ",
                 static_cast<unsigned>(fanIndex + 1),
                 static_cast<unsigned>(wiring.pwmPin),
                 static_cast<unsigned>(wiring.tach[tachIndex].pin));
  if (fan.ready()) {
    serial_.printf("fan_pwm=%u%% ledc_hz=%lu ", fan.percent(),
                   static_cast<unsigned long>(fan.frequencyHz()));
  } else {
    serial_.printf("pwm_fault=zero_requested fault_stage=%s fan_pwm=%u%% ",
                   fan.state() == FanPwm::State::InitFault ? "init" : "write",
                   static_cast<unsigned>(fan.percent()));
  }

  const auto& sample = tach.sample();
  if (!sample.elapsedMs) {
    serial_.println("tach=waiting_for_sample");
  } else {
    serial_.printf("pulses=%lu window_ms=%lu ppr=%u ",
                   static_cast<unsigned long>(sample.pulseCount),
                   static_cast<unsigned long>(sample.elapsedMs),
                   wiring.pulsesPerRevolution);
    serial_.printf("filter=%s ", tach.filterName());
    if (!tach.hasReading()) {
      serial_.println(sample.timing.rawEdges ? "tach=no_qualified_pulses" : "tach=no_pulses");
    } else {
      serial_.printf("rpm_estimate=%.0f\n", tach.selectedRpm(wiring.pulsesPerRevolution));
    }
  }
}

void SerialConsole::setDuty(size_t first, size_t end, uint8_t percent) {
  for (size_t index = first; index < end; ++index) {
    if (!fans_[index].setPercent(percent)) {
      serial_.printf("ERR fan=%u cannot set PWM\n", static_cast<unsigned>(index + 1));
    }
    printFan(index);
  }
}

void SerialConsole::resetInput() {
  length_ = 0;
  overflow_ = false;
  discardLine_ = false;
}
