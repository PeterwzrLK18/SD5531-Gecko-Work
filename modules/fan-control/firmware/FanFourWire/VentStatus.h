#pragma once

#include <ArduinoJson.h>

#include "FanPwm.h"
#include "Tachometer.h"

// 将最近一次测速样本转换为 GetStatus 的 fans 数组。
void writeFanStatus(JsonArray fanList, const FanPwm* fans, const FanTachometers* tachometers);
