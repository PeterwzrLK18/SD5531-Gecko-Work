#include "FanController.h"

bool FanController::validConfig() const {
  if (config_.minRawPercent < 1 || config_.maxRawPercent > 100 ||
      config_.minRawPercent > config_.maxRawPercent) return false;
  return !config_.boostEnabled ||
      (config_.boostRawPercent >= config_.minRawPercent &&
       config_.boostRawPercent <= config_.maxRawPercent &&
       config_.boostDurationMs > 0 && config_.boostDurationMs <= 0x7fffffffUL);
}

void FanController::begin() {
  mode_ = ControlMode::Debug;
  stop();
  if (!validConfig()) phase_ = FanPhase::Fault;
}

int FanController::mapLevel(int level, int minimum, int maximum) {
  if (level <= 0) return 0;
  // 1 恰好映射下限，100 恰好映射上限；按原始百分比整数四舍五入。
  // level=50 在当前50～100范围映射75%，不是50%。
  return minimum + ((level - 1) * (maximum - minimum) + 49) / 99;
}

ControlResult FanController::write(int raw) {
  if (!output_.isReady() || !output_.setRawPercent(raw)) {
    output_.setRawPercent(0);  // 故障仅请求关断，不保证实物已停止。
    phase_ = FanPhase::Fault;
    requestedLevel_ = 0;
    targetRaw_ = 0;
    return ControlResult::DriverFault;
  }
  return ControlResult::Ok;
}

ControlResult FanController::stop() {
  requestedLevel_ = 0;
  targetRaw_ = 0;
  const ControlResult result = write(0);
  if (result == ControlResult::Ok)
    phase_ = validConfig() ? FanPhase::Stopped : FanPhase::Fault;
  return result;
}

ControlResult FanController::setLevel(int level, ControlMode source, uint32_t nowMs) {
  // 校验全部完成后才改状态；非法请求和控制权冲突均保留原目标及输出。
  if (level < 0 || level > 100) return ControlResult::InvalidLevel;
  if (source != mode_) return ControlResult::ModeConflict;
  if (!validConfig()) return ControlResult::InvalidConfig;
  if (phase() == FanPhase::Fault) return ControlResult::DriverFault;
  if (level == 0) return stop();
  const int nextRaw = mapLevel(level, config_.minRawPercent, config_.maxRawPercent);
  const bool wasStopped = phase_ == FanPhase::Stopped;
  requestedLevel_ = level;
  targetRaw_ = nextRaw;
  // 助推中更新目标但不重置计时；运行中调速也不重复助推。
  if (phase_ == FanPhase::Starting) return ControlResult::Ok;
  if (wasStopped && config_.boostEnabled) {
    if (write(config_.boostRawPercent) != ControlResult::Ok) return ControlResult::DriverFault;
    boostStartMs_ = nowMs;
    phase_ = FanPhase::Starting;
  } else {
    if (write(targetRaw_) != ControlResult::Ok) return ControlResult::DriverFault;
    // running 仅表示软件正在输出，不代表已检测到风扇转动。
    phase_ = FanPhase::Running;
  }
  return ControlResult::Ok;
}

ControlResult FanController::setDebugRaw(int percent) {
  if (percent < 0 || percent > 100) return ControlResult::InvalidLevel;
  if (mode_ != ControlMode::Debug) return ControlResult::ModeConflict;
  if (!validConfig()) return ControlResult::InvalidConfig;
  if (phase() == FanPhase::Fault) return ControlResult::DriverFault;
  // 原始PWM调试不受产品运行下限限制，也不执行助推。
  if (write(percent) != ControlResult::Ok) return ControlResult::DriverFault;
  requestedLevel_ = -1;
  targetRaw_ = percent;
  phase_ = percent == 0 ? FanPhase::Stopped : FanPhase::Running;
  return ControlResult::Ok;
}

ControlResult FanController::setMode(ControlMode mode) {
  if (mode == mode_) return ControlResult::Ok;  // 重复切换不打断现有运行。
  // 切换控制权必须先请求停止，清空旧目标，不自动恢复上一模式的输出。
  const ControlResult result = stop();
  if (result == ControlResult::Ok) mode_ = mode;
  return result;
}

void FanController::tick(uint32_t nowMs) {
  if (!output_.isReady()) {
    phase_ = FanPhase::Fault;
    requestedLevel_ = 0;
    targetRaw_ = 0;
    return;
  }
  // 无阻塞等待；无符号差值兼容 millis() 回绕。
  if (phase_ == FanPhase::Starting &&
      static_cast<uint32_t>(nowMs - boostStartMs_) >= config_.boostDurationMs) {
    if (write(targetRaw_) == ControlResult::Ok) phase_ = FanPhase::Running;
  }
}

const char* modeName(ControlMode v) {
  return v == ControlMode::Debug ? "debug" : "remote";
}
const char* phaseName(FanPhase v) {
  switch (v) {
    case FanPhase::Stopped: return "stopped";
    case FanPhase::Starting: return "starting";
    case FanPhase::Running: return "running";
    default: return "fault";
  }
}
const char* resultName(ControlResult v) {
  switch (v) {
    case ControlResult::Ok: return "OK";
    case ControlResult::InvalidLevel: return "INVALID_VALUE";
    case ControlResult::ModeConflict: return "MODE_CONFLICT";
    case ControlResult::InvalidConfig: return "INVALID_CONFIG";
    default: return "DRIVER_FAULT";
  }
}
