#pragma once

#include <Arduino.h>

namespace HardwareConfig {
struct Channel {
  uint8_t pwmPin;
  uint8_t tachPin;
  uint8_t pulsesPerRevolution;
};

// 通道接线表                         PWM, TACH, 每转脉冲数
constexpr Channel kFirstChannelClifford  {8, 12, 2};  // 原双路板风扇 1，也用于单路台架
constexpr Channel kSecondChannelClifford {9, 13, 2};  // 原双路板风扇 2
constexpr Channel kFirstChannelBench     {8,  4, 2};  // 新双路接线风扇 1
constexpr Channel kSecondChannelBench    {9,  5, 2};  // 新双路接线风扇 2
constexpr Channel kH16Channel             {3,  4, 2};  // H16 单路台架
}

// 板型和驱动选项

// 在 Arduino IDE 测旧 H16 单路板时改为 1。编译命令也可以用 -D 覆盖。
#ifndef FAN_USE_H16_BENCH
#define FAN_USE_H16_BENCH 0
#endif

// 默认测试双路外部驱动板。仅测 GPIO8/GPIO12 单路时改为 0。
#ifndef FAN_ENABLE_SECOND_CHANNEL
#define FAN_ENABLE_SECOND_CHANNEL 1
#endif

// 默认两路 TACH 使用 GPIO4/5。接回原 Clifford 双路板时设为 1。
#ifndef FAN_USE_CLIFFORD_DUAL_WIRING
#define FAN_USE_CLIFFORD_DUAL_WIRING 0
#endif

// GPIO8/GPIO12 单风扇台架默认直连，接线前确认蓝线和黄线兼容 3.3 V。
// 单风扇改用外部下拉驱动板时设为 0。
#ifndef FAN_DIRECT_SINGLE_BENCH
#define FAN_DIRECT_SINGLE_BENCH (FAN_USE_H16_BENCH == 0 && FAN_ENABLE_SECOND_CHANNEL == 0)
#endif

// 已确认使用同相、可承受风扇侧 5 V 的外部驱动时设为 1。
// 2N3904 等反相下拉驱动使用 0。
#ifndef FAN_EXTERNAL_PWM_NON_INVERTING
#define FAN_EXTERNAL_PWM_NON_INVERTING 0
#endif

namespace HardwareConfig {
static_assert(FAN_DIRECT_SINGLE_BENCH == 0 ||
              (FAN_DIRECT_SINGLE_BENCH == 1 &&
               FAN_USE_H16_BENCH == 0 && FAN_ENABLE_SECOND_CHANNEL == 0),
              "Direct wiring is only supported for the GPIO8/GPIO12 single-fan bench");
constexpr bool kDirectWiring = FAN_DIRECT_SINGLE_BENCH == 1;
static_assert(FAN_EXTERNAL_PWM_NON_INVERTING == 0 || FAN_EXTERNAL_PWM_NON_INVERTING == 1,
              "FAN_EXTERNAL_PWM_NON_INVERTING must be 0 or 1");
constexpr bool kPwmOutputInverted = !kDirectWiring && FAN_EXTERNAL_PWM_NON_INVERTING == 0;

#if FAN_USE_H16_BENCH == 1
constexpr char kWiringName[] = "H16 single-fan bench";
constexpr Channel kChannels[] = {kH16Channel};
static_assert(kChannels[0].pwmPin != kChannels[0].tachPin &&
              kChannels[0].pulsesPerRevolution > 0, "Invalid bench wiring");
#elif FAN_USE_H16_BENCH == 0
#if FAN_ENABLE_SECOND_CHANNEL == 1
#if FAN_USE_CLIFFORD_DUAL_WIRING == 0
constexpr char kWiringName[] = "GPIO8/4 + GPIO9/5 dual-fan bench";
constexpr Channel kChannels[] = {
    kFirstChannelBench,
    kSecondChannelBench,
};
#elif FAN_USE_CLIFFORD_DUAL_WIRING == 1
constexpr char kWiringName[] = "GPIO8/12 + GPIO9/13 Clifford dual-fan board";
constexpr Channel kChannels[] = {
    kFirstChannelClifford,
    kSecondChannelClifford,
};
#else
#error "FAN_USE_CLIFFORD_DUAL_WIRING must be 0 or 1"
#endif
static_assert(kChannels[0].pwmPin != kChannels[0].tachPin &&
              kChannels[1].pwmPin != kChannels[1].tachPin &&
              kChannels[0].pulsesPerRevolution > 0 &&
              kChannels[1].pulsesPerRevolution > 0 &&
              kChannels[0].pwmPin != kChannels[1].pwmPin &&
              kChannels[0].tachPin != kChannels[1].tachPin &&
              kChannels[0].pwmPin != kChannels[1].tachPin &&
              kChannels[1].pwmPin != kChannels[0].tachPin,
              "Each fan must use its own GPIO pins");
#elif FAN_ENABLE_SECOND_CHANNEL == 0
constexpr const char* kWiringName = kDirectWiring
    ? "GPIO8/GPIO12 direct single-fan bench"
    : "GPIO8/GPIO12 single-fan bench";
constexpr Channel kChannels[] = {kFirstChannelClifford};
static_assert(kChannels[0].pwmPin != kChannels[0].tachPin &&
              kChannels[0].pulsesPerRevolution > 0, "Invalid bench wiring");
#else
#error "FAN_ENABLE_SECOND_CHANNEL must be 0 or 1"
#endif
#else
#error "FAN_USE_H16_BENCH must be 0 or 1"
#endif

constexpr size_t kChannelCount = sizeof(kChannels) / sizeof(kChannels[0]);

// PWM、测速和串口参数
constexpr unsigned long kSerialBaud = 115200;
constexpr uint32_t kPwmFrequencyHz = 25000;  // 四线风扇规范的台架起点，待实测。
constexpr uint8_t kPwmResolutionBits = 10;
constexpr uint32_t kPwmMaxDuty = (1UL << kPwmResolutionBits) - 1;
constexpr uint8_t kStartupPercent = 0;  // 风扇第 4 脚的指令，实际停转由风扇决定。
constexpr uint32_t kTachSampleMs = 1000;
constexpr uint32_t kTachMinEdgeUs = 100;
constexpr uint32_t kCommandTimeoutMs = 2000;

// 串口百分比表示风扇端高电平占空比，GPIO 端按驱动电路极性换算。
constexpr uint32_t gpioDutyForFanPercent(uint8_t percent) {
  const uint32_t gpioPercent = kPwmOutputInverted ? 100UL - percent : percent;
  return (gpioPercent * kPwmMaxDuty + 50) / 100;
}

static_assert(gpioDutyForFanPercent(0) == (kPwmOutputInverted ? kPwmMaxDuty : 0) &&
              gpioDutyForFanPercent(100) == (kPwmOutputInverted ? 0 : kPwmMaxDuty) &&
              gpioDutyForFanPercent(25) == (kPwmOutputInverted ? 767 : 256),
              "Check PWM polarity and endpoints");
}
