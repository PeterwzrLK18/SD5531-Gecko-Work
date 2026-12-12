#include "FanPwm.h"
#include "HardwareConfig.h"
#include "RpmSweep.h"
#include "SerialConsole.h"
#include "Tachometer.h"
#include "VentClock.h"
#include "VentConfigStore.h"
#include "VentWebSocket.h"
#include "VentWifi.h"

namespace {
FanPwm fans[HardwareConfig::kChannelCount];
FanTachometers tachometers[HardwareConfig::kChannelCount];
RpmSweep rpmSweep(Serial, fans, tachometers);
SerialConsole console(Serial, fans, tachometers, rpmSweep);
VentConfigStore config;
VentWifi wifi(Serial, config.active());
VentClock clockSync(Serial);
VentWebSocket webSocket(Serial, fans, tachometers, config, clockSync, wifi);
}

void setup() {
  for (size_t i = 0; i < HardwareConfig::kChannelCount; ++i) {
    const auto& channel = HardwareConfig::kChannels[i];
    fans[i].begin(channel.pwmPin);
    for (size_t j = 0; j < HardwareConfig::kTachInputsPerChannel; ++j) {
      tachometers[i][j].begin(channel.tach[j].pin);
    }
  }
  Serial.begin(HardwareConfig::kSerialBaud);
  console.begin();
  config.begin(Serial);
  webSocket.begin();
  wifi.begin();
}

void loop() {
  const uint32_t nowMs = millis();
  for (auto& fanTachometers : tachometers) {
    for (auto& tachometer : fanTachometers) tachometer.poll(nowMs);
  }
  console.poll(nowMs);
  rpmSweep.poll(millis());

  const uint32_t networkNowMs = millis();
  const bool online = wifi.connected();
  clockSync.poll(config.active(), online, networkNowMs);
  webSocket.poll(online, rpmSweep.active());
  wifi.poll(networkNowMs, online);
}
