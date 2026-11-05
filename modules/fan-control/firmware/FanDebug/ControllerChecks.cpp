#include "ControllerChecks.h"
#include "FanController.h"

namespace {
class FakeOutput : public IFanOutput {
 public:
  bool setRawPercent(int percent) override {
    if (!ready) return false;
    raw = static_cast<uint8_t>(percent);
    return true;
  }
  bool isReady() const override { return ready; }
  uint8_t rawPercent() const override { return raw; }
  bool ready = true;
  uint8_t raw = 0;
};
}

ControllerCheckReport runControllerChecks() {
  ControllerCheckReport report;
  auto check = [&report](bool passed) {
    ++report.checked;
    if (!passed) ++report.failed;
  };
  FakeOutput out;
  FanControlConfig config;
  // 独立测试夹具，故意不引用实际硬件阈值，保证映射断言有固定依据。
  config.minRawPercent = 50;
  config.maxRawPercent = 100;
  FanController c(out, config);
  c.begin();
  check(c.phase() == FanPhase::Stopped && out.raw == 0);
  check(c.setLevel(1, ControlMode::Debug, 0) == ControlResult::Ok && out.raw == 50);
  check(c.setLevel(50, ControlMode::Debug, 0) == ControlResult::Ok && out.raw == 75);
  check(c.setLevel(100, ControlMode::Debug, 0) == ControlResult::Ok && out.raw == 100);
  check(c.setLevel(101, ControlMode::Debug, 0) == ControlResult::InvalidLevel &&
        out.raw == 100 && c.requestedLevel() == 100);
  check(c.setLevel(-1, ControlMode::Debug, 0) == ControlResult::InvalidLevel && out.raw == 100);
  check(c.setLevel(0, ControlMode::Remote, 0) == ControlResult::ModeConflict && out.raw == 100);
  check(c.setLevel(0, ControlMode::Debug, 0) == ControlResult::Ok &&
        out.raw == 0 && c.phase() == FanPhase::Stopped);
  int previous = 0;
  for (int level = 1; level <= 100; ++level) {
    c.setLevel(level, ControlMode::Debug, 0);
    check(out.raw >= 50 && out.raw <= 100 && out.raw >= previous);
    previous = out.raw;
  }
  check(c.setDebugRaw(20) == ControlResult::Ok && out.raw == 20 && c.requestedLevel() == -1);
  check(c.setDebugRaw(101) == ControlResult::InvalidLevel && out.raw == 20);
  check(c.setMode(ControlMode::Remote) == ControlResult::Ok &&
        out.raw == 0 && c.requestedLevel() == 0);
  check(c.setDebugRaw(100) == ControlResult::ModeConflict && out.raw == 0);
  check(c.setLevel(80, ControlMode::Debug, 0) == ControlResult::ModeConflict && out.raw == 0);
  check(c.setLevel(80, ControlMode::Remote, 0) == ControlResult::Ok);
  const int remoteRaw = out.raw;
  check(c.setMode(ControlMode::Remote) == ControlResult::Ok && out.raw == remoteRaw);
  check(c.stop() == ControlResult::Ok && out.raw == 0 && c.mode() == ControlMode::Remote);
  c.setLevel(60, ControlMode::Remote, 0);
  check(c.setMode(ControlMode::Debug) == ControlResult::Ok && out.raw == 0);
  check(c.requestedLevel() == 0 && c.targetRawPercent() == 0);

  // 合成助推参数仅验证状态机，不施加于 GPIO，不是硬件推荐值。
  config.boostEnabled = true;
  config.boostRawPercent = 100;
  config.boostDurationMs = 20;
  FanController boosted(out, config);
  boosted.begin();
  boosted.setLevel(1, ControlMode::Debug, 100);
  check(boosted.phase() == FanPhase::Starting && out.raw == 100);
  boosted.tick(119);
  check(boosted.phase() == FanPhase::Starting);
  boosted.setLevel(60, ControlMode::Debug, 119);
  boosted.tick(120);  // 新目标不能重置启动计时。
  check(boosted.phase() == FanPhase::Running &&
        out.raw == FanController::mapLevel(60, 50, 100));
  boosted.setLevel(1, ControlMode::Debug, 121);
  check(boosted.phase() == FanPhase::Running && out.raw == 50);
  boosted.stop();
  boosted.setLevel(1, ControlMode::Debug, 200);
  boosted.setLevel(1, ControlMode::Debug, 219);  // 重复目标不重复助推。
  boosted.tick(220);
  check(boosted.phase() == FanPhase::Running && out.raw == 50);
  boosted.stop();
  boosted.setLevel(1, ControlMode::Debug, 300);
  boosted.stop();
  boosted.tick(400);
  check(boosted.phase() == FanPhase::Stopped && out.raw == 0);
  boosted.setLevel(1, ControlMode::Debug, 500);
  boosted.setMode(ControlMode::Remote);
  boosted.tick(600);
  check(boosted.phase() == FanPhase::Stopped && out.raw == 0);
  boosted.setMode(ControlMode::Debug);
  boosted.setLevel(1, ControlMode::Debug, 0xfffffff0UL);
  boosted.tick(4);  // millis() 回绕后仍经过20ms。
  check(boosted.phase() == FanPhase::Running && out.raw == 50);
  out.ready = false;
  boosted.tick(5);
  check(boosted.phase() == FanPhase::Fault && boosted.requestedLevel() == 0);
  check(boosted.setLevel(50, ControlMode::Debug, 6) == ControlResult::DriverFault);
  out.ready = true;
  config.minRawPercent = 0;
  FanController invalid(out, config);
  invalid.begin();
  check(invalid.phase() == FanPhase::Fault && out.raw == 0);
  check(invalid.setLevel(50, ControlMode::Debug, 0) == ControlResult::InvalidConfig && out.raw == 0);
  return report;
}
