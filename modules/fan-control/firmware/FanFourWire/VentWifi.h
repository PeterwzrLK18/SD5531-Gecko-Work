#pragma once

#include "VentConfig.h"

class VentWifi {
 public:
  VentWifi(Stream& serial, const VentConfig& config) : serial_(serial), config_(config) {}

  void begin();
  void poll(uint32_t nowMs, bool online);
  bool connected() const;
  const char* hostname() const { return hostname_; }
  String ipAddress() const;

 private:
  void connectNextAp(uint32_t nowMs);

  Stream& serial_;
  const VentConfig& config_;
  char hostname_[7] = {};
  uint32_t attemptStartedMs_ = 0;
  uint16_t attemptWaitMs_ = 0;
  uint8_t nextAp_ = 0;
  uint8_t apAttempts_ = 0;
  bool enabled_ = false;
  bool wasOnline_ = false;
};
