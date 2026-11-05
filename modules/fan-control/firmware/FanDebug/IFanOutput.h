#pragma once
#include <stdint.h>

// 控制器仅依赖输出接口，不依赖 Arduino 或 LEDC，便于换驱动及模拟验证。
class IFanOutput {
 public:
  virtual ~IFanOutput() = default;
  virtual bool setRawPercent(int percent) = 0;
  virtual bool isReady() const = 0;
  virtual uint8_t rawPercent() const = 0;
};
