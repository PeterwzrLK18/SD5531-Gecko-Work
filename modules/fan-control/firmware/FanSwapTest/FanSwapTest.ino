#include "RpmSweep.h"
#include "SerialConsole.h"

namespace {
FanPwm fans[HardwareConfig::kChannelCount];
FanTachometers tachometers[HardwareConfig::kChannelCount];
RpmSweep rpmSweep(Serial, fans, tachometers);
SerialConsole console(Serial, fans, tachometers, rpmSweep);
}

void setup() {
  for (size_t i = 0; i < HardwareConfig::kChannelCount; ++i) {
    const auto& channel = HardwareConfig::kChannels[i];
    fans[i].begin(channel.pwmPin);
    for (size_t j = 0; j < HardwareConfig::kTachInputsPerChannel; ++j) {
      tachometers[i][j].begin(channel.tach[j], channel.pulsesPerRevolution);
    }
  }
  Serial.begin(HardwareConfig::kSerialBaud);
  console.begin();
}

void loop() {
  const uint32_t nowMs = millis();
  for (auto& inputs : tachometers) {
    for (auto& tachometer : inputs) tachometer.poll(nowMs);
  }
  console.poll(nowMs);
  rpmSweep.poll(millis());
}
