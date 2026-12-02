#include "FanPwm.h"

bool FanPwm::begin(uint8_t pin) {
  pin_ = pin;
  // setup 前 GPIO 由复位状态决定，下面只设置固件启动后的输出。
  pinMode(pin_, OUTPUT);
  const auto startupDuty = HardwareConfig::gpioDutyForFanPercent(HardwareConfig::kStartupPercent);
  digitalWrite(pin_, startupDuty == HardwareConfig::kPwmMaxDuty ? HIGH : LOW);
  ready_ = ledcAttach(pin_, HardwareConfig::kPwmFrequencyHz,
                      HardwareConfig::kPwmResolutionBits);
  if (!ready_) {
    releaseOutput();
    return false;
  }
  return setPercent(HardwareConfig::kStartupPercent);
}

bool FanPwm::setPercent(uint8_t percent) {
  if (!ready_ || percent > 100) return false;
  if (!ledcWrite(pin_, HardwareConfig::gpioDutyForFanPercent(percent))) {
    releaseOutput();
    return false;
  }
  percent_ = percent;
  return true;
}

uint32_t FanPwm::frequencyHz() const {
  return ready_ ? ledcReadFreq(pin_) : 0;
}

void FanPwm::releaseOutput() {
  if (ready_) ledcDetach(pin_);
  // 直连时切到高阻；使用外部驱动时给出对应风扇端 100% 的静态电平。
  if (HardwareConfig::kDirectWiring) {
    pinMode(pin_, INPUT);
  } else {
    pinMode(pin_, OUTPUT);
    digitalWrite(pin_, HardwareConfig::kPwmOutputInverted ? LOW : HIGH);
  }
  ready_ = false;
}
