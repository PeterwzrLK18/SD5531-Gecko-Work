#pragma once

#include <Arduino.h>

namespace HardwareConfig {
constexpr size_t kTachInputsPerChannel = 1;

enum class TachFilter { MinEdge100us, Quiet2ms, PulseMedian };

struct TachInput {
  uint8_t pin;
  TachFilter statusFilter = TachFilter::MinEdge100us;
  // Experimental limits, independently adjustable per GPIO at compile time.
  uint32_t minPulseWidthUs = 200;
  uint32_t maxRpm = 8000;
  uint32_t signalTimeoutUs = 1000000;
};

struct Channel {
  uint8_t pwmPin;
  TachInput tach[kTachInputsPerChannel];
  uint8_t pulsesPerRevolution;
};

// 板级 GPIO 映射。每行依次为 PWM GPIO、TACH GPIO、每转脉冲数。
constexpr Channel kChannels[] = {
    {8, {{0}}, 2},  // Fan 1
    {9, {{1, TachFilter::Quiet2ms}}, 2},  // Fan 2 · 沿用 2 ms 筛选，便于换脚前后对照。
};

constexpr size_t kChannelCount = sizeof(kChannels) / sizeof(kChannels[0]);

constexpr bool hasValidWiring() {
  uint64_t usedPins = 0;
  for (const auto& channel : kChannels) {
    if (channel.pulsesPerRevolution == 0 || channel.pwmPin >= 64) return false;
    uint64_t pinBit = 1ULL << channel.pwmPin;
    if (usedPins & pinBit) return false;
    usedPins |= pinBit;
    for (const auto& input : channel.tach) {
      if (input.pin >= 64 || !input.minPulseWidthUs || !input.maxRpm ||
          input.signalTimeoutUs <= input.minPulseWidthUs ||
          uint64_t(input.maxRpm) * channel.pulsesPerRevolution > 60000000ULL ||
          input.signalTimeoutUs <= 60000000ULL /
              (uint64_t(input.maxRpm) * channel.pulsesPerRevolution)) return false;
      pinBit = 1ULL << input.pin;
      if (usedPins & pinBit) return false;
      usedPins |= pinBit;
    }
  }
  return true;
}
static_assert(hasValidWiring(), "Each PWM and TACH signal must use its own GPIO");

// PWM、测速和串口参数
constexpr unsigned long kSerialBaud = 115200;
constexpr uint32_t kPwmFrequencyHz = 25000;  // 四线风扇规范的台架起点，待实测。
constexpr uint8_t kPwmResolutionBits = 10;
constexpr uint32_t kPwmMaxDuty = (1UL << kPwmResolutionBits) - 1;
constexpr uint8_t kStartupPercent = 0;  // 风扇第 4 脚的指令，实际停转由风扇决定。
constexpr uint32_t kTachSampleMs = 1000;
constexpr uint32_t kTachMinEdgeUs = 100;
constexpr uint32_t kRpmTestSettleMs = 5000;  // 四档台架对照的等待时间，待实测。
constexpr uint8_t kRpmTestSampleCount = 10;
constexpr uint32_t kCommandTimeoutMs = 2000;

// 同相驱动的 GPIO 占空比等于风扇端高电平占空比。
constexpr uint32_t gpioDutyForFanPercent(uint8_t percent) {
  return (static_cast<uint32_t>(percent) * kPwmMaxDuty + 50) / 100;
}

static_assert(gpioDutyForFanPercent(kStartupPercent) == 0 &&
              gpioDutyForFanPercent(25) == 256 &&
              gpioDutyForFanPercent(100) == kPwmMaxDuty,
              "Check non-inverting PWM duty and startup level");
}
