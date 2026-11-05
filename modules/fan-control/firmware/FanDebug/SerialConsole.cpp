#include "SerialConsole.h"
#include "HardwareConfig.h"
#include "ControllerChecks.h"

void SerialConsole::begin() {
  Serial.begin(HardwareConfig::kSerialBaud);
  printHelp();
  printStatus();
}

void SerialConsole::poll() {
  // 无阻塞等待；无符号减法兼容 millis() 回绕。
  if (collecting_ && millis() - lastInputMs_ >= HardwareConfig::kCommandInputTimeoutMs) {
    if (!invalid_) Serial.println("ERR INPUT_TIMEOUT: use ! to stop or send newline; output unchanged");
    // 继续丢弃本行，避免后续数字误成为快捷指令。
    invalid_ = true;
  }
  for (uint8_t count = 0; count < 32 && Serial.available() > 0; ++count) {
    consume(static_cast<char>(Serial.read()));
  }
}

void SerialConsole::consume(char ch) {
  // ! 在任何解析阶段都立即请求停止，并取消未完成输入。
  if (ch == '!') {
    collecting_ = false;
    invalid_ = false;
    report(controller_.stop());
    return;
  }
  if (ch == '\r' || ch == '\n') {
    if (collecting_) finishInput();
    return;  // 空行和 CRLF 的第二个换行均忽略。
  }
  if (collecting_) {
    lastInputMs_ = millis();
    if (invalid_) return;
    if (ch < '0' || ch > '9' || digits_ >= 3) {
      invalid_ = true;
      return;
    }
    ++digits_;
    value_ = value_ * 10 + (ch - '0');
    return;
  }
  switch (ch) {
    case '1': apply(0); break;
    case '2': apply(50); break;
    case '3': apply(100); break;
    case '?': printStatus(); break;
    case 'h': printHelp(); break;
    case 't': {
      if (controller_.phase() != FanPhase::Stopped) {
        Serial.println("ERR STOP_FIRST: send ! before software checks");
        break;
      }
      const ControllerCheckReport tests = runControllerChecks();
      Serial.print("controller_checks=");
      Serial.print(tests.failed == 0 ? "PASS" : "FAIL");
      Serial.print(" checked=");
      Serial.print(tests.checked);
      Serial.print(" failed=");
      Serial.println(tests.failed);
      break;
    }
    case 'd': report(controller_.setMode(ControlMode::Debug)); break;
    case 'r': report(controller_.setMode(ControlMode::Remote)); break;
    case 'l':
    case 'p':
      inputType_ = ch;
      collecting_ = true;
      invalid_ = false;
      value_ = 0;
      digits_ = 0;
      lastInputMs_ = millis();
      break;
    default:
      // 丢弃非法行剩余部分，防止数字意外触发运行。
      collecting_ = true;
      invalid_ = true;
      Serial.println("ERR INVALID_COMMAND: output unchanged; send newline to reset input");
      break;
  }
}

void SerialConsole::finishInput() {
  collecting_ = false;
  if (invalid_ || digits_ == 0 || value_ > 100) {
    Serial.println("ERR INVALID_VALUE: use p0..p100 or l0..l100 then newline; output unchanged");
    return;
  }
  if (inputType_ == 'l')
    report(controller_.setLevel(value_, ControlMode::Debug, millis()));
  else
    apply(value_);
}

void SerialConsole::apply(int percent) {
  report(controller_.setDebugRaw(percent));
}

void SerialConsole::report(ControlResult result) {
  Serial.print("result=");
  Serial.println(resultName(result));
  printStatus();
}

void SerialConsole::printStatus() const {
  Serial.print("stage=controller_test mode=");
  Serial.print(modeName(controller_.mode()));
  Serial.print(" phase=");
  Serial.print(phaseName(controller_.phase()));
  Serial.print(" level_percent=");
  if (controller_.requestedLevel() < 0) Serial.print("none");
  else Serial.print(controller_.requestedLevel());
  Serial.print(" target_raw_percent=");
  Serial.print(controller_.targetRawPercent());
  Serial.print(" driver=");
  Serial.print(fan_.isReady() ? "ready" : "fault");
  Serial.print(" gpio=");
  Serial.print(HardwareConfig::kFanPin);
  Serial.print(" configured_freq_hz=");
  Serial.print(HardwareConfig::kPwmFrequencyHz);
  Serial.print(" reported_freq_hz=");
  Serial.print(fan_.frequencyHz());
  Serial.print(" resolution_bits=");
  Serial.print(HardwareConfig::kPwmResolutionBits);
  Serial.print(" raw_percent=");
  Serial.print(fan_.rawPercent());
  Serial.print(" duty=");
  Serial.print(fan_.duty());
  Serial.print('/');
  Serial.print(HardwareConfig::kPwmMaxDuty);
  // 有限计数造成量化误差；这里只报告设置值，不声称测得波形。
  Serial.print(" quantized_percent=");
  Serial.print(fan_.duty() == HardwareConfig::kPwmMaxDuty
                   ? 100.0f
                   : 100.0f * fan_.duty() / (HardwareConfig::kPwmMaxDuty + 1), 2);
  Serial.println(" rotation_feedback=none");
}

void SerialConsole::printHelp() const {
  Serial.println("FanDebug raw PWM: 1=STOP, 2=50%, 3=100%, ?=STATUS, h=HELP");
  Serial.println("p0..p100 + newline = integer raw PWM%; e.g. p80");
  Serial.println("! = STOP and cancel input at any time. Use one command per send.");
  Serial.print("l0..l100 + newline = normalized integer level; l1=");
  Serial.print(HardwareConfig::kRunMinRawPercent);
  Serial.print("% raw, l100=");
  Serial.print(HardwareConfig::kRunMaxRawPercent);
  Serial.println("% raw.");
  Serial.println("d=debug, r=remote; mode changes STOP. Remote transport is not implemented.");
  Serial.println("t=software controller checks using fake output; stop real fan first.");
  Serial.println("! stops in either mode; other serial output commands require debug mode.");
  // 帮助信息读取同一配置，换风机或频率后不留下过时提示。
  Serial.print(HardwareConfig::kPwmFrequencyHz);
  Serial.print("Hz/");
  Serial.print(HardwareConfig::kPwmResolutionBits);
  Serial.print("-bit, provisional run range ");
  Serial.print(HardwareConfig::kRunMinRawPercent);
  Serial.print("..");
  Serial.print(HardwareConfig::kRunMaxRawPercent);
  Serial.print("%; startup boost ");
  Serial.println(HardwareConfig::kStartupBoostEnabled ? "enabled." : "disabled.");
}
