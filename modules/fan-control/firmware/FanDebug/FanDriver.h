#pragma once
#include <Arduino.h>
#include "IFanOutput.h"

class FanDriver : public IFanOutput {
 public:
  void begin();
  bool setRawPercent(int percent) override;
  bool isReady() const override { return ready_; }
  uint8_t rawPercent() const override { return rawPercent_; }
  uint32_t duty() const { return duty_; }
  uint32_t frequencyHz() const;

 private:
  void failStop();
  bool ready_ = false;
  bool attached_ = false;
  uint8_t rawPercent_ = 0;
  uint32_t duty_ = 0;
};
