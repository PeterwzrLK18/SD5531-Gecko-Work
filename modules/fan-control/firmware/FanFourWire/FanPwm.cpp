#include "FanPwm.h"

bool FanPwm::begin(uint8_t pin) {
  pin_ = pin;
  // setup 前 GPIO 由复位状态决定，下面只设置固件启动后的输出。
  pinMode(pin_, OUTPUT);
  const auto startupDuty = HardwareConfig::gpioDutyForFanPercent(HardwareConfig::kStartupPercent);
  digitalWrite(pin_, LOW);
  if (ledcAttach(pin_, HardwareConfig::kPwmFrequencyHz,
                 HardwareConfig::kPwmResolutionBits)) {
    state_ = State::Ready;
    if (ledcWrite(pin_, startupDuty)) {
      percent_ = HardwareConfig::kStartupPercent;
      return true;
    }
  }
  requestZeroOnFault(State::InitFault);
  return false;
}

bool FanPwm::setPercent(uint8_t percent) {
  if (!ready() || percent > 100) return false;
  if (!ledcWrite(pin_, HardwareConfig::gpioDutyForFanPercent(percent))) {
    requestZeroOnFault(State::WriteFault);
    return false;
  }
  percent_ = percent;
  ++commandVersion_;
  return true;
}

uint32_t FanPwm::frequencyHz() const {
  return ready() ? ledcReadFreq(pin_) : 0;
}

void FanPwm::requestZeroOnFault(State fault) {
  if (ready()) ledcDetach(pin_);
  // 停止 LEDC 后用静态低电平尝试请求 0%。
  pinMode(pin_, OUTPUT);
  digitalWrite(pin_, LOW);
  percent_ = 0;
  state_ = fault;
}
