#include "Tachometer.h"

void Tachometer::begin(const HardwareConfig::TachInput& input, uint8_t ppr) {
  pin_ = input.pin;
  const uint64_t rate = uint64_t(input.maxRpm) * ppr;
  const uint32_t minPeriodUs = static_cast<uint32_t>((60000000ULL + rate - 1) / rate);
  diagnostics_.configure(input.minPulseWidthUs, minPeriodUs, input.signalTimeoutUs);
  experimental_ = input.statusFilter == HardwareConfig::TachFilter::PulseMedian;
  legacyFilter_ = input.statusFilter == HardwareConfig::TachFilter::Quiet2ms ?
      HardwareConfig::TachFilter::Quiet2ms : HardwareConfig::TachFilter::MinEdge100us;
  // 双路测试总有候选 TACH 可能悬空，打开弱上拉使空引脚保持高电平。
  pinMode(pin_, INPUT_PULLUP);
  lastSampleMs_ = millis();
  attachInterruptArg(pin_, onChange, this, CHANGE);
}

void ARDUINO_ISR_ATTR Tachometer::onChange(void* context) {
  auto& tach = *static_cast<Tachometer*>(context);
  portENTER_CRITICAL_ISR(&tach.lock_);
  const uint32_t nowUs = micros();
  const bool high = digitalRead(tach.pin_) == HIGH;
  tach.diagnostics_.edge(nowUs, high);
  if (high) {
    portEXIT_CRITICAL_ISR(&tach.lock_);
    return;
  }
  // 先观察原始下降沿，包含下面测速滤波会忽略的短间隔。
  auto& timing = tach.timing_;
  ++timing.rawEdges;
  if (tach.seenRawEdge_) {
    const uint32_t intervalUs = nowUs - tach.lastRawEdgeUs_;
    if (intervalUs < 100) ++timing.under100Us;
    else if (intervalUs < 250) ++timing.from100Us;
    else if (intervalUs < 500) ++timing.from250Us;
    else if (intervalUs < 1000) ++timing.from500Us;
    else if (intervalUs < 2000) ++timing.from1000Us;
    else if (intervalUs < 5000) ++timing.from2000Us;
    else ++timing.from5000Us;
  }
  tach.lastRawEdgeUs_ = nowUs;
  tach.seenRawEdge_ = true;

  if (!tach.seenEdge_ || nowUs - tach.lastEdgeUs_ >= HardwareConfig::kTachMinEdgeUs) {
    ++tach.pulseCount_;
    tach.lastEdgeUs_ = nowUs;
    tach.seenEdge_ = true;
  }
  portEXIT_CRITICAL_ISR(&tach.lock_);
}

void Tachometer::poll(uint32_t nowMs) {
  const uint32_t elapsed = nowMs - lastSampleMs_;
  if (elapsed < HardwareConfig::kTachSampleMs) return;

  uint32_t periods[TachDiagnostics::kMedianSize];
  portENTER_CRITICAL(&lock_);
  diagnostics_.expire(micros());
  sample_.diagnostics = diagnostics_.window;
  diagnostics_.window = {};
  sample_.periodCount = diagnostics_.periodCount;
  for (uint8_t i = 0; i < sample_.periodCount; ++i) periods[i] = diagnostics_.periods[i];
  const uint32_t current = pulseCount_;
  sample_.timing = timing_;
  if (timing_.rawEdges == 0) seenRawEdge_ = false;
  timing_ = {};
  // 长时间没有脉冲时重新接收首个边沿，避免微秒计时回绕影响复转。
  if (current == lastCount_) seenEdge_ = false;
  portEXIT_CRITICAL(&lock_);

  sample_.medianPeriodUs = TachDiagnostics::median(periods, sample_.periodCount);
  sample_.pulseCount = current - lastCount_;
  sample_.elapsedMs = elapsed;
  sample_.endedAtMs = nowMs;
  lastCount_ = current;
  lastSampleMs_ = nowMs;
}
