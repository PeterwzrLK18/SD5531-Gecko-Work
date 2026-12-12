#include "VentWifi.h"

#include <WiFi.h>

void VentWifi::begin() {
  if (!config_.hasActiveAp()) return;
  snprintf(hostname_, sizeof(hostname_), "vent%02u", static_cast<unsigned>(config_.deviceId));
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(hostname_);
  WiFi.setAutoReconnect(false);
  enabled_ = true;
  connectNextAp(millis());
}

bool VentWifi::connected() const {
  return enabled_ && WiFi.status() == WL_CONNECTED;
}

String VentWifi::ipAddress() const {
  return WiFi.localIP().toString();
}

void VentWifi::poll(uint32_t nowMs, bool online) {
  if (!enabled_) return;
  if (!online && wasOnline_) {
    nextAp_ = apAttempts_ = 0;
    attemptWaitMs_ = 0;
  }
  wasOnline_ = online;
  if (!online && nowMs - attemptStartedMs_ >= attemptWaitMs_) {
    WiFi.disconnect(false, false, 0);
    connectNextAp(nowMs);
  }
}

void VentWifi::connectNextAp(uint32_t nowMs) {
  while (!config_.aps[nextAp_].active) {
    nextAp_ = (nextAp_ + 1) % config_.apCount;
    apAttempts_ = 0;
  }
  const auto& ap = config_.aps[nextAp_];
  attemptStartedMs_ = nowMs;
  attemptWaitMs_ = ap.waitMs;
  serial_.printf("vent=%s wifi=connecting ap_index=%u attempt=%u\n", hostname_,
                 static_cast<unsigned>(nextAp_), static_cast<unsigned>(apAttempts_ + 1));
  // Wi-Fi 按优先级轮试，串口、TACH 和调速循环持续运行。
  WiFi.begin(ap.ssid.c_str(), ap.password.c_str());
  if (++apAttempts_ >= ap.retries) {
    nextAp_ = (nextAp_ + 1) % config_.apCount;
    apAttempts_ = 0;
  }
}
