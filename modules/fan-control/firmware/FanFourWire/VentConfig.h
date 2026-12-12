#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

struct VentConfig {
  static constexpr size_t kMaxAps = 5;
  static constexpr size_t kMaxTimeSources = 2;
  static constexpr size_t kMaxConfigBytes = 4096;
  static constexpr char kNtpServer[] = "pool.ntp.org";
  static constexpr char kHttpServer[] = "http://www.google.com/generate_204";

  struct AccessPoint {
    String ssid;
    String password;
    uint16_t waitMs = 10000;
    uint8_t retries = 2;
    bool active = true;
  };

  struct TimeSource {
    uint8_t mode = 0;
    String server;
    uint16_t waitMs = 5000;
    uint8_t retries = 2;
  };

  uint8_t deviceId = 0;
  uint8_t minPwm = 0;
  uint8_t maxPwm = 100;
  uint8_t apCount = 0;
  uint8_t timeCount = 0;
  AccessPoint aps[kMaxAps];
  TimeSource time[kMaxTimeSources];

  bool hasActiveAp() const;
  bool allowsPwm(uint8_t percent) const;
  void toJson(JsonObject out, bool includePasswords) const;
  // 输出写入新建的配置对象，校验失败时调用方丢弃该对象。
  static const char* fromJson(JsonVariantConst input, const VentConfig* prior, VentConfig& result);
};
