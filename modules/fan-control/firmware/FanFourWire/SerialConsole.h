#pragma once

#include "RpmSweep.h"

class SerialConsole {
 public:
  SerialConsole(Stream& serial, FanPwm* fans, const FanTachometers* tachometers, RpmSweep& rpmSweep)
      : serial_(serial), fans_(fans), tachometers_(tachometers), rpmSweep_(rpmSweep) {}

  void begin();
  void poll(uint32_t nowMs);

 private:
  void consume(char ch, uint32_t nowMs);
  void execute();
  void printHelp() const;
  void printStatus() const;
  void printTachTiming(size_t fanIndex, size_t tachIndex) const;
  void printFan(size_t index) const;
  void printFanTach(size_t fanIndex, size_t tachIndex) const;
  void setDuty(size_t first, size_t end, uint8_t percent);
  void resetInput();

  Stream& serial_;
  FanPwm* fans_;
  const FanTachometers* tachometers_;
  RpmSweep& rpmSweep_;
  char buffer_[40] = {};
  size_t length_ = 0;
  uint32_t lastInputMs_ = 0;
  bool overflow_ = false;
  bool discardLine_ = false;
};
