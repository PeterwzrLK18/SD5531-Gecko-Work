#include "VentConfig.h"

namespace {
bool validTiming(JsonObjectConst entry) {
  return (entry["waitTime"].isNull() ||
          (entry["waitTime"].is<uint16_t>() && entry["waitTime"].as<uint16_t>() >= 500)) &&
         (entry["retryCount"].isNull() ||
          (entry["retryCount"].is<uint8_t>() && entry["retryCount"].as<uint8_t>() > 0));
}

}  // namespace

const char* VentConfig::fromJson(JsonVariantConst input, const VentConfig* prior, VentConfig& result) {
  const JsonObjectConst root = input.as<JsonObjectConst>();
  if (root.isNull() || strcmp(root["deviceType"] | "vent", "vent") != 0) return "deviceType must be vent";
  if (!root["deviceID"].is<uint8_t>() || root["deviceID"].as<uint8_t>() > 99) return "deviceID must be 0 to 99";
  if ((!root["minPwm"].isNull() && !root["minPwm"].is<uint8_t>()) ||
      (!root["maxPwm"].isNull() && !root["maxPwm"].is<uint8_t>())) return "Invalid PWM range";
  result.deviceId = root["deviceID"].as<uint8_t>();
  result.minPwm = root["minPwm"] | 0;
  result.maxPwm = root["maxPwm"] | 100;
  if (result.minPwm > result.maxPwm || result.maxPwm > 100) return "Invalid PWM range";

  const auto aps = root["apList"].as<JsonArrayConst>();
  if (aps.isNull() || aps.size() > VentConfig::kMaxAps) return "apList must contain at most five APs";
  for (JsonObjectConst entry : aps) {
    const char* ssid = entry["ssid"] | "";
    if (!ssid[0] || strlen(ssid) > 32 || !validTiming(entry)) return "Invalid AP settings";
    if (!entry["active"].isNull() && !entry["active"].is<bool>()) return "AP active must be true or false";
    for (size_t i = 0; i < result.apCount; ++i) {
      if (result.aps[i].ssid == ssid) return "Duplicate AP SSID";
    }
    auto& ap = result.aps[result.apCount++];
    ap.ssid = ssid;
    ap.waitMs = entry["waitTime"] | 10000u;
    ap.retries = entry["retryCount"] | 2u;
    ap.active = entry["active"] | true;
    const char* password = entry["pwd"].as<const char*>();
    if (!entry["pwd"].isNull() && !password) return "Invalid AP password";
    if (password) {
      if (strlen(password) > 64) return "Invalid AP password";
      ap.password = password;
    } else if (prior) {
      // GetConfig 不回传密码，保存时沿用相同 SSID 的现有凭据。
      for (size_t i = 0; i < prior->apCount; ++i) {
        if (prior->aps[i].ssid == ssid) ap.password = prior->aps[i].password;
      }
    }
  }
  if (result.apCount && !result.hasActiveAp()) return "Enable at least one AP";
  if (prior && !result.apCount) return "Keep at least one AP for remote configuration";

  const auto times = root["timeSync"].as<JsonArrayConst>();
  if (times.isNull() || times.size() > VentConfig::kMaxTimeSources) return "timeSync supports NTP and HTTP";
  for (JsonObjectConst entry : times) {
    if (!entry["mode"].is<uint8_t>() || entry["mode"].as<uint8_t>() > 1 ||
        !validTiming(entry)) return "Invalid timeSync settings";
    const uint8_t mode = entry["mode"].as<uint8_t>();
    for (size_t i = 0; i < result.timeCount; ++i) {
      if (result.time[i].mode == mode) return "Duplicate timeSync mode";
    }
    auto& clock = result.time[result.timeCount++];
    const char* fallback = mode == 0 ? kNtpServer : kHttpServer;
    if (!entry["server"].isNull() && !entry["server"].is<const char*>()) return "Invalid time server";
    clock.server = entry["server"] | fallback;
    if (clock.server.isEmpty() || clock.server.length() > 200 ||
        (mode == 0 && clock.server.indexOf('/') >= 0) ||
        (mode == 1 && !clock.server.startsWith("http://"))) return "Invalid time server";
    clock.mode = mode;
    clock.waitMs = entry["waitTime"] | 5000u;
    clock.retries = entry["retryCount"] | 2u;
  }
  return nullptr;
}

bool VentConfig::hasActiveAp() const {
  for (size_t i = 0; i < apCount; ++i) if (aps[i].active) return true;
  return false;
}

bool VentConfig::allowsPwm(uint8_t percent) const {
  return percent == 0 || (percent >= minPwm && percent <= maxPwm);
}

void VentConfig::toJson(JsonObject out, bool includePasswords) const {
  out["deviceType"] = "vent";
  out["deviceID"] = deviceId;
  out["minPwm"] = minPwm;
  out["maxPwm"] = maxPwm;
  auto apList = out["apList"].to<JsonArray>();
  for (size_t i = 0; i < apCount; ++i) {
    const auto& ap = aps[i];
    auto item = apList.add<JsonObject>();
    item["ssid"] = ap.ssid;
    if (includePasswords) item["pwd"] = ap.password;
    item["waitTime"] = ap.waitMs;
    item["retryCount"] = ap.retries;
    item["active"] = ap.active;
  }
  auto timeSync = out["timeSync"].to<JsonArray>();
  for (size_t i = 0; i < timeCount; ++i) {
    const auto& clock = time[i];
    auto item = timeSync.add<JsonObject>();
    item["mode"] = clock.mode;
    item["server"] = clock.server;
    item["waitTime"] = clock.waitMs;
    item["retryCount"] = clock.retries;
  }
}
