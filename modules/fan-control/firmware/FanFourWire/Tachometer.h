#pragma once

#include "HardwareConfig.h"

class Tachometer {
 public:
  struct EdgeTiming {
    uint32_t rawEdges = 0;
    uint32_t under100Us = 0;
    uint32_t from100Us = 0;
    uint32_t from250Us = 0;
    uint32_t from500Us = 0;
    uint32_t from1000Us = 0;
    uint32_t from2000Us = 0;
    uint32_t from5000Us = 0;
  };

  struct Sample {
    uint32_t pulseCount = 0;
    uint32_t elapsedMs = 0;
    EdgeTiming timing;
  };

  void begin(uint8_t pin);
  void poll(uint32_t nowMs);
  const Sample& sample() const { return sample_; }

 private:
  static void ARDUINO_ISR_ATTR onFallingEdge(void* context);

  portMUX_TYPE lock_ = portMUX_INITIALIZER_UNLOCKED;
  EdgeTiming timing_;
  uint32_t lastRawEdgeUs_ = 0;
  bool seenRawEdge_ = false;
  uint32_t pulseCount_ = 0;
  uint32_t lastEdgeUs_ = 0;
  bool seenEdge_ = false;
  uint32_t lastCount_ = 0;
  uint32_t lastSampleMs_ = 0;
  Sample sample_;
};
