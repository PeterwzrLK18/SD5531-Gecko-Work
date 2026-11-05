#pragma once

struct ControllerCheckReport {
  int checked = 0;
  int failed = 0;
};

// 仅使用模拟输出，不操作真实驱动；测试参数不作为硬件配置。
ControllerCheckReport runControllerChecks();
