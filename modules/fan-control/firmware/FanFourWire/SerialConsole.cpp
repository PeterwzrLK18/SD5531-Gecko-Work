#include "SerialConsole.h"

#include <cstring>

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
  serial_.printf("Four-wire fan controller | %s | pwm_driver=%s\n",
                 HardwareConfig::kWiringName,
                 HardwareConfig::kPwmOutputInverted ? "inverting" : "non_inverting");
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
    if (value < 0) return;
    consume(static_cast<char>(value), nowMs);
  }
}

void SerialConsole::consume(char ch, uint32_t nowMs) {
  lastInputMs_ = nowMs;
  if (ch == '!') {
    resetInput();
    discardLine_ = true;
    setDuty(0, HardwareConfig::kChannelCount, 0);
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
    printTachTiming();
    return;
  }
  if (!target && strcmp(command, "help") == 0) {
    printHelp();
    return;
  }

  const char* duty = strtok_r(nullptr, " \t", &rest);
  uint8_t percent;
  if (strcmp(command, "p") || !target || !parsePercent(duty, percent) ||
      strtok_r(nullptr, " \t", &rest)) {
    serial_.println("ERR expected p <1|2|all> <0..100>, ?, tach, or help");
    return;
  }
  if (strcmp(target, "all") == 0) {
    setDuty(0, HardwareConfig::kChannelCount, percent);
    return;
  }
  if (target[0] < '1' || target[0] > '2' || target[1] != '\0' ||
      static_cast<size_t>(target[0] - '1') >= HardwareConfig::kChannelCount) {
    serial_.println("ERR fan channel is unavailable");
    return;
  }
  const size_t index = target[0] - '1';
  setDuty(index, index + 1, percent);
}

void SerialConsole::printHelp() const {
  serial_.printf("p <%s> <0..100>  fan-pin high duty in %%\n",
                 HardwareConfig::kChannelCount == 2 ? "1|2|all" : "1|all");
  serial_.println("? status | tach edge intervals | ! request 0% on all channels | help");
  serial_.println("0% is a speed command; verify physical stop on your fan.");
}

void SerialConsole::printStatus() const {
  for (size_t index = 0; index < HardwareConfig::kChannelCount; ++index) {
    printFan(index);
  }
}

void SerialConsole::printTachTiming() const {
  for (size_t index = 0; index < HardwareConfig::kChannelCount; ++index) {
    const auto& wiring = HardwareConfig::kChannels[index];
    const auto& sample = tachometers_[index].sample();
    serial_.printf("fan=%u TACH_GPIO=%u ", static_cast<unsigned>(index + 1), wiring.tachPin);
    if (!sample.elapsedMs) {
      serial_.println("tach=waiting_for_sample");
      continue;
    }
    const auto& timing = sample.timing;
    serial_.printf("window_ms=%lu raw_edges=%lu accepted_pulses=%lu "
                   "interval_us: <100=%lu 100-249=%lu 250-499=%lu 500-999=%lu "
                   "1000-1999=%lu 2000-4999=%lu >=5000=%lu\n",
                   static_cast<unsigned long>(sample.elapsedMs),
                   static_cast<unsigned long>(timing.rawEdges),
                   static_cast<unsigned long>(sample.pulseCount),
                   static_cast<unsigned long>(timing.under100Us),
                   static_cast<unsigned long>(timing.from100Us),
                   static_cast<unsigned long>(timing.from250Us),
                   static_cast<unsigned long>(timing.from500Us),
                   static_cast<unsigned long>(timing.from1000Us),
                   static_cast<unsigned long>(timing.from2000Us),
                   static_cast<unsigned long>(timing.from5000Us));
  }
}

void SerialConsole::printFan(size_t index) const {
  const auto& wiring = HardwareConfig::kChannels[index];
  const auto& fan = fans_[index];
  const auto& tach = tachometers_[index];
  serial_.printf("fan=%u PWM_GPIO=%u TACH_GPIO=%u ",
                 static_cast<unsigned>(index + 1), wiring.pwmPin, wiring.tachPin);
  if (fan.ready()) {
    serial_.printf("fan_pwm=%u%% ledc_hz=%lu ", fan.percent(),
                   static_cast<unsigned long>(fan.frequencyHz()));
  } else {
    serial_.print("pwm_fault=release_requested ");
  }

  const auto& sample = tach.sample();
  if (!sample.elapsedMs) {
    serial_.println("tach=waiting_for_sample");
  } else {
    serial_.printf("pulses=%lu window_ms=%lu ppr=%u ",
                   static_cast<unsigned long>(sample.pulseCount),
                   static_cast<unsigned long>(sample.elapsedMs),
                   wiring.pulsesPerRevolution);
    if (sample.pulseCount == 0) {
      serial_.println("tach=no_pulses");
    } else {
      const double rpm = sample.pulseCount * 60000.0 /
                         (sample.elapsedMs * wiring.pulsesPerRevolution);
      serial_.printf("rpm_estimate=%.0f\n", rpm);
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
