#pragma once

#include "HardwareConfig.h"

class FanPwm {
 public:
  enum class State { Uninitialized, Ready, InitFault, WriteFault };

  bool begin(uint8_t pin);
  bool setPercent(uint8_t percent);
  bool ready() const { return state_ == State::Ready; }
  State state() const { return state_; }
  uint8_t percent() const { return percent_; }
  uint32_t commandVersion() const { return commandVersion_; }
  uint32_t frequencyHz() const;

 private:
  void requestZeroOnFault(State fault);

  uint8_t pin_ = 0;
  uint8_t percent_ = 0;
  uint32_t commandVersion_ = 0;
  State state_ = State::Uninitialized;
};
