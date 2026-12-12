#include "VentConfigStore.h"

#include <LittleFS.h>
#include <esp_partition.h>

#if __has_include("secrets.h")
#include "secrets.h"
#endif

#ifndef VENT_WIFI_SSID
#define VENT_WIFI_SSID ""
#endif
#ifndef VENT_WIFI_PASSWORD
#define VENT_WIFI_PASSWORD ""
#endif
#ifndef VENT_DEVICE_ID
#define VENT_DEVICE_ID 0
#endif

namespace {
constexpr char kConfigPath[] = "/config.json";
constexpr char kTempPath[] = "/config.tmp";
constexpr char kPartition[] = "spiffs";
static_assert(VENT_DEVICE_ID >= 0 && VENT_DEVICE_ID <= 99, "VENT_DEVICE_ID must be 0..99");

bool isErasedPartition() {
  const auto* part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA,
                                              ESP_PARTITION_SUBTYPE_DATA_SPIFFS, kPartition);
  if (!part) return false;
  const size_t partitionSize = part->size;
  uint8_t block[1024];
  for (size_t offset = 0; offset < partitionSize; offset += sizeof(block)) {
    const size_t count = min(sizeof(block), partitionSize - offset);
    if (esp_partition_read(part, offset, block, count) != ESP_OK) return false;
    for (size_t i = 0; i < count; ++i) {
      if (block[i] != 0xff) return false;
    }
  }
  return true;
}

VentConfig bootstrapConfig() {
  VentConfig result;
  result.deviceId = VENT_DEVICE_ID;
  if (VENT_WIFI_SSID[0]) result.aps[result.apCount++] = {VENT_WIFI_SSID, VENT_WIFI_PASSWORD, 10000, 2, true};
  result.time[result.timeCount++] = {0, VentConfig::kNtpServer, 5000, 2};
  result.time[result.timeCount++] = {1, VentConfig::kHttpServer, 3500, 1};
  return result;
}

bool writeConfig(const VentConfig& config) {
  JsonDocument doc;
  config.toJson(doc.to<JsonObject>(), true);
  if (doc.overflowed()) return false;
  File file = LittleFS.open(kTempPath, "w");
  if (!file) return false;
  const size_t expected = measureJson(doc);
  const size_t written = serializeJson(doc, file);
  file.close();
  // LittleFS 同分区 rename 原子替换，失败时保留旧配置。
  return written == expected && LittleFS.rename(kTempPath, kConfigPath);
}
}  // namespace

void VentConfigStore::begin(Stream& serial) {
  active_ = bootstrapConfig();
  if (active_.hasActiveAp()) source_ = "secrets";
  mounted_ = LittleFS.begin(false, "/littlefs", 4, kPartition);
  // 只初始化已确认全部擦除的分区，已有文件系统挂载失败时保留数据。
  if (!mounted_ && isErasedPartition() && LittleFS.format()) {
    mounted_ = LittleFS.begin(false, "/littlefs", 4, kPartition);
  }
  if (mounted_ && LittleFS.exists(kConfigPath)) {
    File file = LittleFS.open(kConfigPath, "r");
    JsonDocument doc;
    if (file && file.size() <= VentConfig::kMaxConfigBytes &&
        !deserializeJson(doc, file, DeserializationOption::NestingLimit(6))) {
      VentConfig loaded;
      const char* error = VentConfig::fromJson(doc.as<JsonVariantConst>(), nullptr, loaded);
      if (!error) {
        active_ = loaded;
        source_ = "littlefs";
      } else {
        serial.printf("vent config_invalid=%s\n", error);
      }
    } else {
      serial.println("vent config_invalid=read");
    }
  } else if (mounted_ && active_.hasActiveAp() && writeConfig(active_)) {
    source_ = "littlefs_seeded";
  }
  saved_ = active_;
  serial.printf("vent config=%s littlefs=%s\n", source_, mounted_ ? "ready" : "unavailable");
}

const char* VentConfigStore::save(JsonVariantConst input) {
  if (!mounted_) return "LittleFS unavailable";
  VentConfig next;
  if (const char* error = VentConfig::fromJson(input, &saved_, next)) return error;
  if (!writeConfig(next)) return "Could not save /config.json";
  saved_ = next;
  restartRequired_ = true;
  return nullptr;
}
