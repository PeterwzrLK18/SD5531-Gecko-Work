# 四线风扇台架说明

固件入口 [FanFourWire.ino](firmware/FanFourWire/FanFourWire.ino)。适用于使用独立 25 kHz PWM 输入的 12 V 四线风扇。它提供两路独立开环调速和数字 TACH 计数。每只风扇的 12 V 和 GND 走电源回路，现有开集电极级负责拉低第 4 脚。PCB、风扇或晶体管更换后需复测波形。

## 选择接线配置

| 配置 | 风扇 | PWM 输出 | TACH 输入 |
| --- | --- | --- | --- |
| 默认双路 | 1 | GPIO8，蓝线经下拉驱动级 | GPIO4，黄线，外部 3.3 V 上拉 |
| 默认双路 | 2 | GPIO9，蓝线经下拉驱动级 | GPIO5，黄线，外部 3.3 V 上拉 |
| 原 Clifford 双路板 | 1 | GPIO8，Clifford H7-1，蓝线经下拉驱动级 | GPIO12，Clifford H5-1，黄线 |
| 原 Clifford 双路板 | 2 | GPIO9，Clifford H8-1，蓝线经下拉驱动级 | GPIO13，Clifford H6-1，黄线 |
| 单路直连（限 3.3 V 兼容信号） | 1 | GPIO8，蓝线 | GPIO12，黄线 |
| 现有 H16 单路板 | 1 | GPIO3，Clifford H16-2 | GPIO4，Clifford H16-3 |

使用原 Clifford 双路板时，在 [HardwareConfig.h](firmware/FanFourWire/HardwareConfig.h) 将 `FAN_USE_CLIFFORD_DUAL_WIRING` 设为 `1`，两路 TACH 切换到 GPIO12 和 GPIO13。

默认启用双路板，使用外部 PWM 下拉驱动和 3.3 V TACH 上拉。切换到 GPIO8/GPIO12 单路台架时，在 [HardwareConfig.h](firmware/FanFourWire/HardwareConfig.h) 将 `FAN_ENABLE_SECOND_CHANNEL` 设为 `0`。使用现有 H16 单路板时，将 `FAN_USE_H16_BENCH` 设为 `1`，H16 同样使用外部驱动和上拉。固件使用 GPIO 下降沿中断计数，并抑制间隔小于 100 μs 的重复边沿。ESP32、风扇控制板和风扇供电共地。GPIO 引脚使用表中的信号脚，H5～H8 标着 5 V 的脚是电源线。

外部 PWM 驱动默认反相，适用于 2N3904 开集电极级。若已确认使用同相、可承受风扇侧 5 V 上拉的独立驱动，设 `FAN_EXTERNAL_PWM_NON_INVERTING=1`。启动行的 `pwm_driver` 会显示极性。该选项仅影响 PWM，双路 TACH 仍是普通输入，使用外部 3.3 V 上拉。

双路配置接上驱动前，先断开 12 V，确认连接后仍能启动和烧录。GPIO8/9 在复位时决定启动模式，检查复位期间的实际电平和驱动输入负载。即使 GPIO 上没有直接接下拉电阻，NPN 基极级也可能把 GPIO9 拉低，导致无法正常启动。合宙经典款 GPIO12/13 共用板载 D4/D5，Flash 使用 DIO，接好 TACH 上拉后需验证实际高电平和边沿。参考 [Espressif 启动说明](https://docs.espressif.com/projects/esptool/en/latest/esp32c3/advanced-topics/boot-mode-selection.html) 和 [合宙板资料](https://wiki-zh.luatos.org/chips/esp32c3/board.html)。

Arduino IDE 选择 `AirM2M_CORE_ESP32C3`、Arduino-ESP32 `3.3.12`、`No OTA` 分区和 `115200` 上传速率。串口监视器使用 `115200` 波特和换行。

接线前确认蓝线兼容 ESP32 的 3.3 V GPIO，黄线为可用 3.3 V 上拉的测速输出且无更高电压。直连模式让蓝线 PWM 与 GPIO8 同相，并在 GPIO12 启用内部弱上拉，启动行包含 `direct single-fan bench`。GPIO8/GPIO12 单风扇改用外部驱动时，将 `FAN_DIRECT_SINGLE_BENCH` 设为 `0`，使用上述外部驱动极性和普通 TACH 输入模式。

## 串口操作

串口监视器用 **115200** 和 **换行（LF）**。完整命令、测速回显和快速检查见 [四线风扇串口命令](串口命令.md)。

## 实物验收

1. 单接一只风扇，分别下发 `p 1 0` 和 `p 1 100`，用万用表测风扇第 4 脚对 GND。前者应为低电平，后者在直连时应接近 3.3 V，使用外部下拉驱动时应恢复到风扇的内部上拉电平。
2. 发 `p 1 25`、`p 1 50`、`p 1 75`，用示波器测同一点，确认周期约 40 µs、低电平 ≤0.8 V，且风扇端高电平占空比依次约为 25%、50%、75%。阈值采用 [常见四线 PWM 规范](https://cdn.noctua.at/media/Noctua_PWM_specifications_white_paper.pdf)，实际型号有专用规格时以其为准。
3. 观察 TACH 波形，确认低、高电平并校对每转脉冲数。速度稳定后用 `?` 记录转速，并观察另一通道是否保持原指令。
4. 单路通过后，切换为双路配置并接第二只，重复测量。再让两只同时运行，检查电源启动电流、复位和烧录、两路转速及 0% 时的实际行为。

以上是实物验收步骤。风扇 2 已完成单路功能复测，风扇 1 和双路同时运行仍待验证。

- [风扇 2 调速与测速复测](docs/2026-12-01-fan2-functional-retest.md)
- [风扇 2 的 GPIO13/4 测速对照与 GPIO9 复位记录](docs/2026-12-01-fan2-pwm-tach-bench-test.md)
