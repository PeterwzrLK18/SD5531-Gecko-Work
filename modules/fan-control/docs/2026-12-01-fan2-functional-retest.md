# Fan 2 PWM and TACH Functional Retest

**风扇 2 调速与测速功能复测**

**Test date / 测试日期**　2026-12-01，19:34（UTC+8）

## English

Fan 2 passed the single-channel bench test for PWM control and TACH feedback. The settled speed fell from **4,136 RPM at 100% PWM** to **2,490 RPM at 50% PWM**, a decrease of about **40%**. At **0% PWM**, the firmware counted **zero TACH pulses** over a 1,000 ms window. The serial log establishes zero detected pulses at 0%. Visual confirmation of blade stop was not recorded.

The serial log identified **GPIO9 as PWM** and **GPIO4 as TACH** for Fan 2. The firmware estimated speed using **two pulses per revolution**. The test sent `p 2 100`, `p 2 50`, and `p 2 0`, then read the settled status with `?` at each setting. The immediate replies to the 50% and 0% commands showed **4,106 RPM** and **2,547 RPM**, respectively. Those readings came from the last completed sample window around each change. The table uses the later `?` readings for the settled results.

The firmware reported **25 kHz** at 50%. At 100%, `ledc_hz=0` is expected because the fan PWM input is held high. Fan 1 and simultaneous dual-channel operation were outside the scope of this retest.

## 中文

风扇 2 通过本次单路台架的 PWM 调速和 TACH 测速测试。PWM 从 **100% 降到 50%** 后，稳定转速从 **4,136 RPM 降到 2,490 RPM**，约下降 **40%**。PWM 为 **0%** 时，固件在 **1,000 ms** 内检测到 **0 个 TACH 脉冲**。本次记录未包含叶片是否停止的目视确认。

串口显示风扇 2 使用 **GPIO9 输出 PWM、GPIO4 读取 TACH**。固件按**每转 2 个脉冲**估算转速。测试依次发送 `p 2 100`、`p 2 50`、`p 2 0`，每档稳定后用 `?` 查看。50% 和 0% 指令刚发出时分别回显 **4,106 RPM** 和 **2,547 RPM**，取自切换时最近一次已完成的测速窗口。下表采用随后用 `?` 读取的稳定结果。

50% 时固件回报 **25 kHz**。100% 时风扇 PWM 输入保持高电平，`ledc_hz=0` 是预期回读。本次复测范围为风扇 2 单路，风扇 1 与双路同时运行仍待验证。

## Settled serial readings / 稳定串口读数

| Time / 时间 | PWM command / PWM 指令 | Sample window / 采样窗口 | TACH pulses / 脉冲数 | RPM estimate / 转速估算 |
| --- | --- | ---: | ---: | ---: |
| 19:34:15.225 | `p 2 100` | 1001 ms | 138 | 4,136 RPM |
| 19:34:22.227 | `p 2 50` | 1000 ms | 83 | 2,490 RPM |
| 19:34:30.529 | `p 2 0` | 1000 ms | 0 | `tach=no_pulses` |

[Earlier GPIO13 and GPIO4 comparison / 前次 GPIO13 与 GPIO4 对照记录](2026-12-01-fan2-pwm-tach-bench-test.md)
