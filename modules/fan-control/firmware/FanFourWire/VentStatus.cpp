#include "VentStatus.h"

void writeFanStatus(JsonArray fanList, const FanPwm* fans, const FanTachometers* tachometers) {
  for (size_t i = 0; i < HardwareConfig::kChannelCount; ++i) {
    JsonObject fan = fanList.add<JsonObject>();
    fan["channel"] = i + 1;
    fan["pwm_percent"] = fans[i].percent();
    fan["pwm_ready"] = fans[i].ready();
    JsonArray inputs = fan["tach"].to<JsonArray>();
    const auto& wiring = HardwareConfig::kChannels[i];
    for (size_t j = 0; j < HardwareConfig::kTachInputsPerChannel; ++j) {
      JsonObject tach = inputs.add<JsonObject>();
      const auto& input = wiring.tach[j];
      const auto& sample = tachometers[i][j].sample();
      const bool quietFilter = input.statusFilter == HardwareConfig::TachFilter::Quiet2ms;
      const uint32_t pulses = quietFilter ? sample.timing.edgesAfter2msQuiet() : sample.pulseCount;
      tach["gpio"] = input.pin;
      tach["filter"] = quietFilter ? "quiet_2ms" : "min_edge_100us";
      tach["sample_ended_ms"] = sample.endedAtMs;
      tach["window_ms"] = sample.elapsedMs;
      tach["raw_edges"] = sample.timing.rawEdges;
      if (!sample.elapsedMs) {
        tach["status"] = "waiting";
      } else if (pulses) {
        tach["status"] = "ok";
        tach["rpm"] = sample.rpmForPulses(pulses, wiring.pulsesPerRevolution);
      } else {
        tach["status"] = sample.timing.rawEdges ? "no_qualified_pulses" : "no_pulses";
      }
    }
  }
}
