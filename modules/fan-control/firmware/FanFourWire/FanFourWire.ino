#include "HardwareConfig.h"
#include "SerialConsole.h"

FanPwm fans[HardwareConfig::kChannelCount];
Tachometer tachometers[HardwareConfig::kChannelCount];
SerialConsole console(Serial, fans, tachometers);

void setup() {
  for (size_t i = 0; i < HardwareConfig::kChannelCount; ++i) {
    const auto& channel = HardwareConfig::kChannels[i];
    fans[i].begin(channel.pwmPin);
    tachometers[i].begin(channel.tachPin);
  }
  Serial.begin(HardwareConfig::kSerialBaud);
  console.begin();
}

void loop() {
  const uint32_t nowMs = millis();
  for (auto& tach : tachometers) tach.poll(nowMs);
  console.poll(nowMs);
}
