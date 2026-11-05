#include "FanDriver.h"
#include "SerialConsole.h"
#include "HardwareConfig.h"

FanDriver fan;
FanController controller(fan, [] {
  FanControlConfig config;
  config.minRawPercent = HardwareConfig::kRunMinRawPercent;
  config.maxRawPercent = HardwareConfig::kRunMaxRawPercent;
  // 当前风扇直接起转已通过初筛，按讨论结果禁用助推。
  config.boostEnabled = HardwareConfig::kStartupBoostEnabled;
  return config;
}());
SerialConsole console(fan, controller);

void setup() {
  // 先建立停止输出，再启动串口；不等待电脑打开串口监视器。
  fan.begin();
  controller.begin();
  console.begin();
}

void loop() {
  console.poll();
  controller.tick(millis());
}
