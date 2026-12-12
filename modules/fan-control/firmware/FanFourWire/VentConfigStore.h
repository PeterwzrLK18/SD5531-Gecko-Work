#pragma once

#include "VentConfig.h"

class VentConfigStore {
 public:
  void begin(Stream& serial);
  const VentConfig& active() const { return active_; }
  const VentConfig& saved() const { return saved_; }
  bool restartRequired() const { return restartRequired_; }
  const char* source() const { return source_; }
  const char* save(JsonVariantConst input);

 private:
  VentConfig active_;
  VentConfig saved_;
  bool mounted_ = false;
  bool restartRequired_ = false;
  const char* source_ = "defaults";
};
