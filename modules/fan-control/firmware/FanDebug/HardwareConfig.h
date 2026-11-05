#pragma once
#include <Arduino.h>

namespace HardwareConfig {
// PWM引脚唯一配置入口；合宙经典款IO12为第4孔位，API使用GPIO编号。
// IO12与板载D4 LED共用，需保持Flash为DIO，不得再用LED逻辑写该脚。
// 2026-11-04由GPIO5迁移到GPIO12；当前引脚仍需硬件回归。
constexpr uint8_t kFanPin = 12;
// 静态实测已确认：高电平导通，低电平关断。
constexpr uint8_t kOffLevel = LOW;
constexpr unsigned long kSerialBaud = 115200;
// 当前风扇原型已由用户暂时采用，不代表最佳频率；更换风机需重测。
constexpr uint32_t kPwmFrequencyHz = 1000;
constexpr uint8_t kPwmResolutionBits = 10;
constexpr uint32_t kPwmMaxDuty = (1UL << kPwmResolutionBits) - 1;
// 2026-11-03 用户确认的临时运行范围，单位为原始 PWM 百分比。
// 50% 已完成5次直接起转与约2分钟初筛，不是测得的物理极限。
// 仅供后续归一化控制使用；不限制串口 p0～p100 原始测试入口。
constexpr uint8_t kRunMinRawPercent = 50;
constexpr uint8_t kRunMaxRawPercent = 100;
constexpr uint8_t kStopRawPercent = 0;
// 助推尚未测试，不提供可误用为已确认值的输出或持续时间。
constexpr bool kStartupBoostParametersConfirmed = false;
// 用户同意先开发直接起转；助推路径保留但当前硬件禁用。
constexpr bool kStartupBoostEnabled = false;
static_assert(kRunMinRawPercent > 0 &&
              kRunMinRawPercent <= kRunMaxRawPercent &&
              kRunMaxRawPercent <= 100, "Invalid provisional fan range");
// 只丢弃未完成输入，不是风扇自动停机超时，单位 ms。
constexpr unsigned long kCommandInputTimeoutMs = 2000;
}
