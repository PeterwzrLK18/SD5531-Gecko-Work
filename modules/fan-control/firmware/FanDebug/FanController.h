#pragma once
#include "IFanOutput.h"

enum class ControlMode { Debug, Remote };
enum class FanPhase { Stopped, Starting, Running, Fault };
enum class ControlResult { Ok, InvalidLevel, ModeConflict, DriverFault, InvalidConfig };

struct FanControlConfig {
  // 通用控制器不预填某台风扇的阈值，必须由入口注入硬件配置。
  // 未填时配置无效，保持停止并报告fault，避免误用经验值。
  int minRawPercent = 0;
  int maxRawPercent = 0;
  // 默认禁用助推；0 是未采用占位，不是已验证的硬件参数。
  bool boostEnabled = false;
  int boostRawPercent = 0;
  uint32_t boostDurationMs = 0;
};

class FanController {
 public:
  FanController(IFanOutput& output, const FanControlConfig& config)
      : output_(output), config_(config) {}
  void begin();
  ControlResult setLevel(int level, ControlMode source, uint32_t nowMs);
  ControlResult setDebugRaw(int percent);
  ControlResult setMode(ControlMode mode);
  ControlResult stop();  // 本地 ! 可跨模式停止，不抢占控制权。
  void tick(uint32_t nowMs);

  ControlMode mode() const { return mode_; }
  FanPhase phase() const { return output_.isReady() ? phase_ : FanPhase::Fault; }
  int requestedLevel() const { return requestedLevel_; }  // -1 表示原始PWM命令
  int targetRawPercent() const { return targetRaw_; }
  static int mapLevel(int level, int minimum, int maximum);

 private:
  bool validConfig() const;
  ControlResult write(int raw);
  IFanOutput& output_;
  FanControlConfig config_;
  ControlMode mode_ = ControlMode::Debug;
  FanPhase phase_ = FanPhase::Stopped;
  int requestedLevel_ = 0;
  int targetRaw_ = 0;
  uint32_t boostStartMs_ = 0;
};

const char* modeName(ControlMode value);
const char* phaseName(FanPhase value);
const char* resultName(ControlResult value);
