#include "Tachometer.h"

void Tachometer::begin(uint8_t pin) {
  // 直连台架试用 ESP32 的弱上拉；外部驱动板使用板上的 3.3 V 上拉。
  pinMode(pin, HardwareConfig::kDirectWiring ? INPUT_PULLUP : INPUT);
  lastSampleMs_ = millis();
  attachInterruptArg(pin, onFallingEdge, this, FALLING);
}

void ARDUINO_ISR_ATTR Tachometer::onFallingEdge(void* context) {
  auto& tach = *static_cast<Tachometer*>(context);
  const uint32_t nowUs = micros();
  portENTER_CRITICAL_ISR(&tach.lock_);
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

  portENTER_CRITICAL(&lock_);
  const uint32_t current = pulseCount_;
  sample_.timing = timing_;
  if (timing_.rawEdges == 0) seenRawEdge_ = false;
  timing_ = {};
  // 长时间没有脉冲时重新接收首个边沿，避免微秒计时回绕影响复转。
  if (current == lastCount_) seenEdge_ = false;
  portEXIT_CRITICAL(&lock_);

  sample_.pulseCount = current - lastCount_;
  sample_.elapsedMs = elapsed;
  lastCount_ = current;
  lastSampleMs_ = nowMs;
}
