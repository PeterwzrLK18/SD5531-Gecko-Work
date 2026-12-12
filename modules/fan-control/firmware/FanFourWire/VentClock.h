#pragma once

#include "VentConfig.h"
#include <freertos/queue.h>

class VentClock {
 public:
  explicit VentClock(Stream& serial) : serial_(serial) {}

  void poll(const VentConfig& config, bool online, uint32_t nowMs);
  bool setManual(int64_t epochUs);
  static int64_t utcMicros();
  bool synced() const { return source_ != nullptr; }
  const char* source() const { return source_ ? source_ : "unsynced"; }

 private:
  struct HttpResult {
    time_t utcSeconds = 0;
    int64_t sampledUs = 0;
    uint32_t generation = 0;
  };

  static void httpWorker(void* instance);
  void stopNtp();
  void advance(uint8_t retries);

  Stream& serial_;
  const char* source_ = nullptr;
  QueueHandle_t httpResults_ = nullptr;
  const VentConfig::TimeSource* httpSource_ = nullptr;
  uint32_t httpGeneration_ = 0;
  uint32_t generation_ = 0;
  uint32_t ntpStartedMs_ = 0;
  uint8_t method_ = 0;
  uint8_t attempts_ = 0;
  bool wasOnline_ = false;
  bool ntpActive_ = false;
  bool httpActive_ = false;
};
