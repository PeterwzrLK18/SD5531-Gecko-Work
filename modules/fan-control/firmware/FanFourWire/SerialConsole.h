#pragma once

#include "FanPwm.h"
#include "Tachometer.h"

class SerialConsole {
 public:
  SerialConsole(Stream& serial, FanPwm* fans, Tachometer* tachometers)
      : serial_(serial), fans_(fans), tachometers_(tachometers) {}

  void begin();
  void poll(uint32_t nowMs);

 private:
  void consume(char ch, uint32_t nowMs);
  void execute();
  void printHelp() const;
  void printStatus() const;
  void printTachTiming() const;
  void printFan(size_t index) const;
  void setDuty(size_t first, size_t end, uint8_t percent);
  void resetInput();

  Stream& serial_;
  FanPwm* fans_;
  Tachometer* tachometers_;
  char buffer_[40] = {};
  size_t length_ = 0;
  uint32_t lastInputMs_ = 0;
  bool overflow_ = false;
  bool discardLine_ = false;
};
