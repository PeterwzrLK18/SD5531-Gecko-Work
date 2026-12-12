#pragma once

#include <WebSocketsServer.h>

#include "PwmSchedule.h"
#include "VentClock.h"
#include "VentConfigStore.h"
#include "VentStatus.h"
#include "VentWifi.h"

class VentWebSocket {
 public:
  VentWebSocket(Stream& serial, FanPwm* fans, const FanTachometers* tachometers,
                VentConfigStore& config, VentClock& clock, const VentWifi& wifi)
      : serial_(serial), fans_(fans), tachometers_(tachometers), config_(config),
        clock_(clock), wifi_(wifi), schedule_(fans) {}

  void begin();
  void poll(bool online, bool rpmTestActive);

 private:
  void pollHeartbeat();
  void reply(uint8_t client, const uint8_t* data, size_t length);
  const char* handlePwm(uint8_t client, JsonVariantConst request, JsonDocument& response);
  const char* schedulePwm(uint8_t client, JsonVariantConst request, uint8_t channel,
                          uint8_t percent, JsonDocument& response);
  void sendPwmResult(const PwmSchedule::Result& result);
  void send(uint8_t client, const JsonDocument& response);

  Stream& serial_;
  FanPwm* fans_;
  const FanTachometers* tachometers_;
  VentConfigStore& config_;
  VentClock& clock_;
  const VentWifi& wifi_;
  PwmSchedule schedule_;
  WebSocketsServer server_{80};
  int64_t lastHeartbeatUs_ = 0;
  uint32_t heartbeatSequence_ = 0;
  bool rpmTestActive_ = false;
  bool listening_ = false;
  bool mdnsStarted_ = false;
};
