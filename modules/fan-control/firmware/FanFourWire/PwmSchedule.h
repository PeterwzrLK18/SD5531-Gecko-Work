#pragma once

#include <optional>

#include "FanPwm.h"

// 当前协议允许设备同时持有一条预约。
class PwmSchedule {
 public:
  struct Command {
    int64_t targetUtcUs;
    uint32_t sequence;
    uint8_t client;
    uint8_t channel;
    uint8_t percent;
  };

  struct Result {
    Command command;
    const char* stage;
    const char* error;
  };

  explicit PwmSchedule(FanPwm* fans) : fans_(fans) {}

  bool active() const { return pending_.has_value(); }
  bool schedule(const Command& command, int64_t delayUs);
  std::optional<Result> poll(bool rpmTestActive);
  std::optional<Result> overrideChannel(uint8_t channel);
  void disconnectClient(uint8_t client);
  void clear() { pending_.reset(); }

 private:
  struct Pending {
    Command command;
    int64_t deadlineUs;
    uint32_t commandVersion;
  };

  Result finish(const char* stage, const char* error = nullptr);

  FanPwm* fans_;
  std::optional<Pending> pending_;
};
