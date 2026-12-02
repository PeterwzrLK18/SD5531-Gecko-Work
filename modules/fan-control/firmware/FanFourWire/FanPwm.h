#pragma once

#include "HardwareConfig.h"

class FanPwm {
 public:
  bool begin(uint8_t pin);
  bool setPercent(uint8_t percent);
  bool ready() const { return ready_; }
  uint8_t percent() const { return percent_; }
  uint32_t frequencyHz() const;

 private:
  void releaseOutput();

  uint8_t pin_ = 0;
  uint8_t percent_ = 0;
  bool ready_ = false;
};
