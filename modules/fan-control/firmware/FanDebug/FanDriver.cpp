#include "FanDriver.h"
#include "HardwareConfig.h"

void FanDriver::begin() {
  // 先请求关断，不等待串口；这不保证 setup() 前的复位瞬态。
  digitalWrite(HardwareConfig::kFanPin, HardwareConfig::kOffLevel);
  pinMode(HardwareConfig::kFanPin, OUTPUT);
  attached_ = ledcAttach(HardwareConfig::kFanPin,
                         HardwareConfig::kPwmFrequencyHz,
                         HardwareConfig::kPwmResolutionBits);
  if (!attached_ || !ledcWrite(HardwareConfig::kFanPin, 0)) {
    failStop();
    return;
  }
  ready_ = true;
  rawPercent_ = 0;
  duty_ = 0;
}

bool FanDriver::setRawPercent(int percent) {
  // 非法数值保留原输出，不静默截断或钳位。
  if (percent < 0 || percent > 100) return false;
  if (!ready_) {
    if (percent == 0) failStop();
    return false;
  }
  // 原始占空比直接换算并四舍五入，不作最低值映射。
  // Arduino-ESP32 LEDC 将最大计数值作为常高处理，0 为常低。
  const uint32_t nextDuty =
      (static_cast<uint32_t>(percent) * HardwareConfig::kPwmMaxDuty + 50) / 100;
  if (!ledcWrite(HardwareConfig::kFanPin, nextDuty)) {
    failStop();
    return false;
  }
  rawPercent_ = static_cast<uint8_t>(percent);
  duty_ = nextDuty;
  return true;
}

uint32_t FanDriver::frequencyHz() const {
  return ready_ ? ledcReadFreq(HardwareConfig::kFanPin) : 0;
}

void FanDriver::failStop() {
  // API 失败时尝试脱离 PWM 并拉低，不报告成功运行。
  if (attached_) ledcDetach(HardwareConfig::kFanPin);
  attached_ = false;
  digitalWrite(HardwareConfig::kFanPin, HardwareConfig::kOffLevel);
  pinMode(HardwareConfig::kFanPin, OUTPUT);
  ready_ = false;
  rawPercent_ = 0;
  duty_ = 0;
}
