#include "VentWebSocket.h"

#include <ESPmDNS.h>
#include <cmath>
#include <esp_timer.h>

namespace {
constexpr double kLastUtcSecond = 253402300799.0;  // 9999-12-31 23:59:59 UTC
constexpr int64_t kHeartbeatIntervalUs = 2000000;  // 2 秒

void writeUtc(JsonDocument& response, const char* field, int64_t micros) {
  // 按秒和毫秒分别格式化，避免大浮点数在 ArduinoJson 中丢失小数。
  char timestamp[32];
  snprintf(timestamp, sizeof(timestamp), "%lld.%03ld",
           static_cast<long long>(micros / 1000000), static_cast<long>((micros / 1000) % 1000));
  response[field] = serialized(timestamp);
}

const char* setUtcTime(JsonVariantConst request, VentClock& clock) {
  if (!request["t"].is<double>()) return "t must be UTC Unix seconds";
  if (!request["dt"].is<int32_t>()) return "dt must be an integer in milliseconds";

  // sta4 的 t 用秒，dt 用毫秒。串口采样仍使用独立的 millis()。
  const double adjusted = request["t"].as<double>() + request["dt"].as<int32_t>() / 1000.0;
  if (!std::isfinite(adjusted) || adjusted < 0 || adjusted > kLastUtcSecond) {
    return "UTC time out of range";
  }
  return clock.setManual(std::llround(adjusted * 1000000.0)) ? nullptr : "Could not set UTC clock";
}
}  // namespace

void VentWebSocket::begin() {
  server_.onEvent([this](uint8_t client, WStype_t type, uint8_t* data, size_t length) {
    if (type == WStype_TEXT) reply(client, data, length);
    if (type == WStype_DISCONNECTED) schedule_.disconnectClient(client);
  });
}

void VentWebSocket::poll(bool online, bool rpmTestActive) {
  rpmTestActive_ = rpmTestActive;
  if (!online) {
    schedule_.clear();
    if (listening_) {
      server_.close();
      if (mdnsStarted_) MDNS.end();
      listening_ = false;
      mdnsStarted_ = false;
      serial_.println("vent wifi=disconnected");
    }
    return;
  }
  if (!listening_) {
    server_.begin();
    mdnsStarted_ = MDNS.begin(wifi_.hostname());
    if (mdnsStarted_) MDNS.addService("ws", "tcp", 80);
    const String ip = wifi_.ipAddress();
    serial_.printf("vent=%s wifi=connected url=ws://%s/ws\n", wifi_.hostname(), ip.c_str());
    listening_ = true;
  }
  if (const auto result = schedule_.poll(rpmTestActive_)) sendPwmResult(*result);
  server_.loop();
  pollHeartbeat();
}

void VentWebSocket::pollHeartbeat() {
  // 用启动后的单调时钟计时，UTC 对时不会影响心跳间隔。
  const int64_t nowUs = esp_timer_get_time();
  if (nowUs - lastHeartbeatUs_ < kHeartbeatIntervalUs || server_.connectedClients() == 0) return;
  lastHeartbeatUs_ = nowUs;

  JsonDocument heartbeat;
  heartbeat["type"] = "heartbeat";
  heartbeat["dtype"] = "vent";
  heartbeat["did"] = config_.active().deviceId;
  heartbeat["uptime_ms"] = nowUs / 1000;
  heartbeat["seq"] = ++heartbeatSequence_;
  String payload;
  serializeJson(heartbeat, payload);
  server_.broadcastTXT(payload);
}

const char* VentWebSocket::handlePwm(uint8_t client, JsonVariantConst request, JsonDocument& response) {
  if (rpmTestActive_) return "Serial RPM test is running";
  if (!request["id"].is<uint8_t>()) return "Invalid fan id";
  const uint8_t channel = request["id"].as<uint8_t>();
  if (channel >= HardwareConfig::kChannelCount) return "Invalid fan id";
  if (!request["pwm"].is<uint8_t>() || request["pwm"].as<uint8_t>() > 100) {
    return "PWM must be an integer from 0 to 100";
  }
  auto& fan = fans_[channel];
  if (!fan.ready()) return "Fan PWM unavailable";
  const uint8_t percent = request["pwm"].as<uint8_t>();
  if (!config_.active().allowsPwm(percent)) return "PWM outside configured range";
  if (request["mode"].isNull()) return schedulePwm(client, request, channel, percent, response);
  const char* mode = request["mode"] | "";
  if (strcmp(mode, "immediate") != 0) return "Invalid PWM mode";

  // 同一通道的立即指令优先，已排程的旧指令随后不会覆盖新输出。
  if (const auto cancelled = schedule_.overrideChannel(channel)) sendPwmResult(*cancelled);
  if (!fan.setPercent(percent)) return "Could not write PWM";
  response["mode"] = "immediate";
  response["stage"] = "executed";
  response["id"] = channel;
  response["pwm"] = percent;
  if (clock_.synced()) writeUtc(response, "t", VentClock::utcMicros());
  return nullptr;
}

const char* VentWebSocket::schedulePwm(uint8_t client, JsonVariantConst request, uint8_t channel,
                                      uint8_t percent, JsonDocument& response) {
  if (!clock_.synced()) return "Synchronize UTC first";
  if (!request["t"].is<double>()) return "t must be UTC Unix seconds";
  const double seconds = request["t"].as<double>();
  if (!std::isfinite(seconds) || seconds < 0 || seconds > kLastUtcSecond) {
    return "UTC time out of range";
  }
  const int64_t nowUs = VentClock::utcMicros();
  const int64_t targetUs = std::llround(seconds * 1000000.0);
  const uint32_t sequence = request["sn"].as<uint32_t>();
  if (targetUs <= nowUs) return "Target UTC time has passed";
  const PwmSchedule::Command command{targetUs, sequence, client, channel, percent};
  if (!schedule_.schedule(command, targetUs - nowUs)) return "Another PWM command is scheduled";
  response["stage"] = "scheduled";
  writeUtc(response, "target_t", targetUs);
  writeUtc(response, "t", nowUs);
  return nullptr;
}

void VentWebSocket::sendPwmResult(const PwmSchedule::Result& result) {
  const int64_t nowUs = VentClock::utcMicros();
  const auto& command = result.command;
  JsonDocument response;
  response["r"] = "SetPWM";
  response["sn"] = command.sequence;
  response["s"] = result.error == nullptr;
  response["stage"] = result.stage;
  response["id"] = command.channel;
  response["pwm"] = command.percent;
  writeUtc(response, "target_t", command.targetUtcUs);
  writeUtc(response, "t", nowUs);
  if (result.error) response["m"] = result.error;
  else response["delta_ms"] = nowUs / 1000 - command.targetUtcUs / 1000;
  send(command.client, response);
}

void VentWebSocket::reply(uint8_t client, const uint8_t* data, size_t length) {
  if (!length || length > VentConfig::kMaxConfigBytes) return;
  JsonDocument request;
  if (deserializeJson(request, data, length, DeserializationOption::NestingLimit(6))) return;
  if (!request["sn"].is<uint32_t>()) return;

  JsonDocument response;
  const char* command = request["c"] | "";
  response["r"] = command;
  response["sn"] = request["sn"].as<uint32_t>();
  if (strcmp(command, "SetUTCTime") == 0) {
    const char* error = schedule_.active()
                            ? "Wait for the scheduled PWM command"
                            : setUtcTime(request.as<JsonVariantConst>(), clock_);
    response["s"] = error == nullptr;
    if (error) {
      response["m"] = error;
    } else {
      writeUtc(response, "t", VentClock::utcMicros());
    }
  } else if (strcmp(command, "GetConfig") == 0) {
    response["s"] = true;
    response["source"] = config_.source();
    response["restart_required"] = config_.restartRequired();
    config_.saved().toJson(response["config"].to<JsonObject>(), false);
  } else if (strcmp(command, "SetConfig") == 0) {
    const char* error = config_.save(request["config"].as<JsonVariantConst>());
    response["s"] = error == nullptr;
    if (error) response["m"] = error;
    else response["restart_required"] = true;
  } else if (strcmp(command, "SetPWM") == 0) {
    const char* error = handlePwm(client, request.as<JsonVariantConst>(), response);
    response["s"] = error == nullptr;
    if (error) response["m"] = error;
  } else if (strcmp(command, "GetStatus") == 0) {
    response["s"] = true;
    response["dtype"] = "vent";
    response["did"] = config_.active().deviceId;
    response["uptime_ms"] = millis();
    response["time_synced"] = clock_.synced();
    response["time_source"] = clock_.source();
    if (clock_.synced()) writeUtc(response, "t", VentClock::utcMicros());
    writeFanStatus(response["fans"].to<JsonArray>(), fans_, tachometers_);
  } else {
    response["s"] = false;
    response["m"] = "Unsupported command";
  }
  send(client, response);
}

void VentWebSocket::send(uint8_t client, const JsonDocument& response) {
  String payload;
  serializeJson(response, payload);
  server_.sendTXT(client, payload);
}
