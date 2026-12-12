#include "PwmSchedule.h"

#include <esp_timer.h>

bool PwmSchedule::schedule(const Command& command, int64_t delayUs) {
  if (pending_) {
    // 同一客户端重发同一个请求时，沿用已建立的预约。
    const auto& current = pending_->command;
    return current.client == command.client && current.sequence == command.sequence &&
           current.channel == command.channel && current.percent == command.percent &&
           current.targetUtcUs == command.targetUtcUs;
  }

  // 提交时转换成单调时钟的截止点，执行时不再用 UTC 计算等待时间。
  pending_ = Pending{command, esp_timer_get_time() + delayUs,
                     fans_[command.channel].commandVersion()};
  return true;
}

std::optional<PwmSchedule::Result> PwmSchedule::poll(bool rpmTestActive) {
  if (!pending_) return std::nullopt;
  auto& fan = fans_[pending_->command.channel];
  if (rpmTestActive || fan.commandVersion() != pending_->commandVersion) {
    return finish("cancelled", "Overridden by serial control");
  }
  if (esp_timer_get_time() < pending_->deadlineUs) return std::nullopt;
  if (!fan.setPercent(pending_->command.percent)) return finish("failed", "Could not write PWM");
  return finish("executed");
}

std::optional<PwmSchedule::Result> PwmSchedule::overrideChannel(uint8_t channel) {
  if (!pending_ || pending_->command.channel != channel) return std::nullopt;
  return finish("cancelled", "Overridden by immediate PWM");
}

void PwmSchedule::disconnectClient(uint8_t client) {
  if (pending_ && pending_->command.client == client) clear();
}

PwmSchedule::Result PwmSchedule::finish(const char* stage, const char* error) {
  const Result result{pending_->command, stage, error};
  clear();
  return result;
}
