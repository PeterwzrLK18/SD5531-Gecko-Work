#include "VentClock.h"

#include <HTTPClient.h>
#include <esp_netif_sntp.h>
#include <esp_timer.h>
#include <sys/time.h>

namespace {
bool setClock(int64_t epochUs) {
  timeval target{};
  target.tv_sec = static_cast<time_t>(epochUs / 1000000);
  target.tv_usec = static_cast<suseconds_t>(epochUs % 1000000);
  return settimeofday(&target, nullptr) == 0;
}

int leapYearsThrough(int year) {
  return year / 4 - year / 100 + year / 400;
}

time_t utcFromCalendar(const tm& parsed) {
  constexpr int kMonthStarts[] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334, 365};
  const int year = parsed.tm_year + 1900;
  const int month = parsed.tm_mon;
  if (year < 2020 || year > 9999 || month < 0 || month >= 12) return 0;
  const bool leap = leapYearsThrough(year) != leapYearsThrough(year - 1);
  const int monthLength = kMonthStarts[month + 1] - kMonthStarts[month] + (leap && month == 1);
  if (parsed.tm_mday < 1 || parsed.tm_mday > monthLength || parsed.tm_sec > 59) return 0;
  const int64_t days = (year - 1970) * 365LL + leapYearsThrough(year - 1) - leapYearsThrough(1969) +
      kMonthStarts[month] + (leap && month > 1) + parsed.tm_mday - 1;
  return static_cast<time_t>(days * 86400 + parsed.tm_hour * 3600 + parsed.tm_min * 60 + parsed.tm_sec);
}

time_t readHttpDate(const VentConfig::TimeSource& source) {
  NetworkClient client;
  HTTPClient request;
  request.setConnectTimeout(source.waitMs);
  request.setTimeout(source.waitMs);
  if (!request.begin(client, source.server)) return 0;
  const char* headers[] = {"Date", "Age"};
  request.collectHeaders(headers, 2);
  request.addHeader("Cache-Control", "no-cache");
  const int status = request.GET();
  const String date = request.header("Date");
  const long age = request.header("Age").toInt();
  request.end();
  if (status < 200 || status >= 400 || date.isEmpty() || age > 0) return 0;
  tm parsed{};
  const char* end = strptime(date.c_str(), "%a, %d %b %Y %H:%M:%S GMT", &parsed);
  return end && !*end ? utcFromCalendar(parsed) : 0;
}
}

int64_t VentClock::utcMicros() {
  timeval now{};
  gettimeofday(&now, nullptr);
  return static_cast<int64_t>(now.tv_sec) * 1000000 + now.tv_usec;
}

void VentClock::httpWorker(void* instance) {
  auto& self = *static_cast<VentClock*>(instance);
  HttpResult result;
  result.generation = self.httpGeneration_;
  result.utcSeconds = readHttpDate(*self.httpSource_);
  result.sampledUs = esp_timer_get_time();
  xQueueOverwrite(self.httpResults_, &result);
  vTaskDelete(nullptr);
}

void VentClock::stopNtp() {
  if (!ntpActive_) return;
  esp_netif_sntp_deinit();
  ntpActive_ = false;
}

bool VentClock::setManual(int64_t epochUs) {
  stopNtp();
  if (!setClock(epochUs)) return false;
  source_ = "manual";
  return true;
}

void VentClock::advance(uint8_t retries) {
  if (++attempts_ >= retries) {
    ++method_;
    attempts_ = 0;
  }
}

void VentClock::poll(const VentConfig& config, bool online, uint32_t nowMs) {
  if (online != wasOnline_) {
    ++generation_;
    method_ = attempts_ = 0;
    stopNtp();
    wasOnline_ = online;
  }
  if (httpActive_) {
    HttpResult result;
    if (xQueueReceive(httpResults_, &result, 0) == pdTRUE) {
      httpActive_ = false;
      // 手动对时成功或 Wi-Fi 重连后，忽略旧请求的返回值。
      if (online && !synced() && result.generation == generation_) {
        if (result.utcSeconds > 0 &&
            setClock(static_cast<int64_t>(result.utcSeconds) * 1000000 +
                     esp_timer_get_time() - result.sampledUs)) {
          source_ = "http";
          serial_.printf("vent utc_synced=%s\n", source_);
        } else {
          advance(httpSource_->retries);
        }
      }
    }
  }
  if (!online || synced() || method_ >= config.timeCount || httpActive_) return;
  const auto& method = config.time[method_];
  if (method.mode == 0) {
    if (!ntpActive_) {
      esp_sntp_config_t sntp = ESP_NETIF_SNTP_DEFAULT_CONFIG(method.server.c_str());
      ntpActive_ = esp_netif_sntp_init(&sntp) == ESP_OK;
      ntpStartedMs_ = nowMs;
      if (!ntpActive_) advance(method.retries);
    } else if (esp_netif_sntp_sync_wait(0) == ESP_OK) {
      stopNtp();
      source_ = "ntp";
      serial_.printf("vent utc_synced=%s\n", source_);
    } else if (nowMs - ntpStartedMs_ >= method.waitMs) {
      stopNtp();
      advance(method.retries);
    }
    return;
  }

  // HTTP Date 只有秒级精度，网络请求放在任务内，主循环继续读串口和 TACH。
  if (!httpResults_) httpResults_ = xQueueCreate(1, sizeof(HttpResult));
  httpSource_ = &method;
  httpGeneration_ = generation_;
  if (httpResults_) {
    httpActive_ = xTaskCreate(httpWorker, "vent-http-clock", 6144, this, 1, nullptr) == pdPASS;
  }
  if (!httpActive_) advance(method.retries);
}
