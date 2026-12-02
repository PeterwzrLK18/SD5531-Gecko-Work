# Fan 2 PWM and TACH Bench Test

**风扇 2 PWM 调速与 TACH 测速台架记录**

**Test date / 测试日期**　2026-12-01，UTC+8

## English

### Conclusion

Fan 2 noticeably slowed when PWM was reduced from 100% to 50%. Moving TACH from GPIO13 to GPIO4 reduced the raw falling-edge count at 50% from **21,077 to 81 in roughly one second**, with intervals shorter than 100 µs falling from **20,992 to zero**. The settled speed estimate on GPIO4 was **about 2,450 RPM**. The current breadboard uses GPIO4 for TACH.

### Setup and method

- The test used an AirM2M CORE ESP32-C3, the H21 Fan 2 header, a 12 V four-wire PWM fan, and the `FanFourWire` firmware. The ESP32 ran on USB power. The fan used a separate 12 V supply with a common ground. The serial monitor used COM7 at 115200 baud.
- GPIO9 drove the 2N3904 through R5 (1 kΩ), with R6 (47 kΩ) pulling down the base. The firmware used an inverting driver configuration with PWM set to 25 kHz. R4 (10 kΩ) pulled TACH up to 3.3 V, and the firmware configured the pin as a standard input. The comparison moved only the Fan 2 TACH connection and its firmware pin assignment. The PWM commands and speed calculation were the same in both runs.
- Send `p 2 100`, let the speed settle, and use `?` for RPM and `tach` for falling-edge statistics. Repeat after sending `p 2 50` and waiting a few seconds. The immediate reply to `p` uses the last completed sample window. RPM estimates assume two pulses per revolution, which was not independently verified for this fan.

### Test sequence

1. **Reset comparison, 16:31–16:37.** With GPIO9 connected to R5, the ESP32 entered download mode and printed `waiting for download` after reset both with and without the fan’s 12 V supply. With the GPIO9-to-R5 jumper removed, reset produced the `Four-wire fan controller` banner. For the bench test, `p 2 100` was sent after startup, then the jumper and 12 V supply were restored while the ESP32 was running.
2. **TACH on GPIO13, 16:38–16:39.** At 100%, the settled readings were 4,200–4,256 RPM. At 50%, the fan noticeably slowed, while the firmware reported 145,770 RPM in one window. The following `tach` window showed a large number of intervals shorter than 100 µs, with 4,834 pulses still accepted by the filter.
3. **TACH on GPIO4, 16:53–16:54.** After the test build was uploaded, the startup log confirmed `fan=2 PWM_GPIO=9 TACH_GPIO=4`. The immediate reply to `p 2 50` showed 4,110 RPM from the preceding window. Once the fan settled, `?` showed 2,460 RPM. The following `tach` window recorded 81 raw falling edges and accepted all 81. The log ends at the settled 50% setting. A settled return-to-100% reading is still pending.

### GPIO9, GPIO12, and GPIO13

| Pin | Effect and evidence |
| --- | --- |
| **GPIO9** | ESP32-C3 BOOT strapping pin. With the R5 and 2N3904 base circuit connected on this breadboard, reset entered download mode. Removing the jumper restored normal startup. A build that must reset with all wiring connected should use a free non-strapping PWM pin and be retested with that wiring. |
| **GPIO12** | Connected to the board’s active-high **D4** LED. With a weak pull-up, the LED branch may load the TACH signal and reduce its high-level noise margin. A similar symptom was reported from an earlier direct-wire test. This bench run did not include a controlled GPIO12 comparison. The firmware’s GPIO8/GPIO12 single-fan direct mode enables the internal weak pull-up on TACH if that mode was used. |
| **GPIO13** | Connected to the board’s active-high **D5** LED. This test used the external 10 kΩ pull-up with the internal pull-up disabled. At 100%, readings were plausible. At 50%, many short-interval edges were recorded. The extra edges disappeared when TACH moved to GPIO4 under the same PWM and pull-up conditions. D5 loading is a possible contributor. Comparing the TACH high levels and glitches on both pins would help establish its role. |

## 中文

### 结论

风扇 2 从 100% 切到 50% PWM 后明显降速。将 TACH 从 GPIO13 移到 GPIO4 后，50% 档约一秒内的原始下降沿从 **21,077 降到 81 个**，小于 100 µs 的间隔从 **20,992 次降到 0 次**。GPIO4 的稳定转速估算为 **约 2,450 RPM**。目前面包板采用 GPIO4 测速。

### 接线与测试方法

- 使用合宙 CORE ESP32-C3、H21 风扇 2、12 V 四线 PWM 风扇和 `FanFourWire` 固件。ESP32 用 USB 供电，风扇用独立 12 V 电源，两路共地。串口为 COM7、115200 波特。
- GPIO9 经 R5（1 kΩ）驱动 2N3904，R6（47 kΩ）下拉基极。固件使用反相输出，PWM 设为 25 kHz。TACH 经 R4（10 kΩ）上拉到 3.3 V，固件配置为普通输入。对照测试只改了第 2 路 TACH 的接线和固件引脚，调速指令和测速算法沿用原配置。
- 先发 `p 2 100`，待转速稳定后用 `?` 读 RPM、`tach` 读下降沿分布。再发 `p 2 50`，等待几秒后重复读取。`p` 指令的即时回显使用最近一次已完成的测速窗口。固件按每转 2 个脉冲估算 RPM，本次未独立校验风扇的每转脉冲数。

### 测试过程

1. **启动对照，16:31–16:37。** GPIO9 接到 R5 时，风扇 12 V 接上和断开两种情况下，复位均进入 `DOWNLOAD` 并显示 `waiting for download`。拔掉 GPIO9 → R5 后复位，串口出现 `Four-wire fan controller`。随后保持 ESP32 运行，发 `p 2 100`，接回跳线，再恢复 12 V，继续测试。
2. **GPIO13 测速，16:38–16:39。** 100% 稳定读到 4,200–4,256 RPM。切到 50% 后风扇明显降速，但固件一度读到 145,770 RPM。紧接着的 `tach` 窗口显示大量小于 100 µs 的边沿间隔，100 µs 的滤波仍接受了 4,834 个脉冲。
3. **GPIO4 测速，16:53–16:54。** 上传测试固件后，启动日志确认 `fan=2 PWM_GPIO=9 TACH_GPIO=4`。切到 50% 的即时回显为 4,110 RPM，来自切换前的窗口。稳定后 `?` 显示 2,460 RPM，随后的 `tach` 一秒内有 81 个原始下降沿，全部被接收。日志记录到 50% 稳定档，尚无切回 100% 后的稳定读数。

### GPIO9、GPIO12 和 GPIO13

| 引脚 | 影响与证据 |
| --- | --- |
| **GPIO9** | ESP32-C3 的 BOOT 启动配置脚。当前面包板上，接入 R5 和 2N3904 基极支路后，复位进入下载模式。拔掉跳线后恢复正常启动。若接好线就要能复位启动，PWM 应改用空闲的非启动配置脚，并在新接线下复测。 |
| **GPIO12** | 合宙板的高电平有效 LED **D4** 接在此脚。作 TACH 输入时，LED 支路可能给弱上拉增加负载，降低高电平的抗干扰余量。此前四线直连出现过类似读数异常，本次没有 GPIO12 的受控对照数据。若当时使用的是固件的 GPIO8/GPIO12 单路直连配置，TACH 会使用内部弱上拉。 |
| **GPIO13** | 高电平有效 LED **D5** 接在此脚。本次用的是外部 10 kΩ 上拉，固件没有启用内部上拉。100% 档读数合理，50% 档出现大量短间隔边沿。同条件改用 GPIO4 后异常消失。D5 的负载是可能的因素，具体贡献需要量测两路的 TACH 高电平和毛刺才能确认。 |

## Serial measurements / 串口实测数据

Each row records a single settled `?` or `tach` window. A dash indicates a field that the command did not print. Interval counts are listed in the order `<100`, `100–249`, `250–499`, `500–999`, `1000–1999`, `2000–4999`, and `≥5000` µs.

下表保留稳定档的 `?` 与 `tach` 读数，每行对应一个窗口。空白字段用 `—` 表示该指令未打印的字段。斜线分隔的间隔计数依次为 `<100`、`100–249`、`250–499`、`500–999`、`1000–1999`、`2000–4999`、`≥5000` µs。

| Time / 时间 | GPIO | PWM | Command / 指令 | Window / 窗口 (ms) | Raw edges / 原始边沿 | Accepted pulses / 接收脉冲 | Interval counts / 间隔计数 | RPM |
| --- | ---: | ---: | --- | ---: | ---: | ---: | --- | ---: |
| 16:38:45.673 | 13 | 100% | `?` | 1001 | — | 142 | — | 4,256 |
| 16:38:47.755 | 13 | 100% | `tach` | 1001 | 142 | 142 | 0 / 0 / 0 / 0 / 0 / 8 / 134 | — |
| 16:38:54.891 | 13 | 100% | `?` | 1000 | — | 140 | — | 4,200 |
| 16:38:57.261 | 13 | 100% | `tach` | 1001 | 144 | 144 | 0 / 0 / 0 / 0 / 0 / 14 / 130 | — |
| 16:39:10.015 | 13 | 50% | `?` | 1000 | — | 4859 | — | 145,770 |
| 16:39:12.484 | 13 | 50% | `tach` | 1000 | 21077 | 4834 | 20992 / 0 / 0 / 0 / 0 / 0 / 85 | — |
| 16:54:16.139 | 4 | 50% | `?` | 1000 | — | 82 | — | 2,460 |
| 16:54:19.093 | 4 | 50% | `tach` | 1001 | 81 | 81 | 0 / 0 / 0 / 0 / 0 / 0 / 81 | — |

## References / 参考资料

- Onboard LEDs and pin functions / 板载 LED 与引脚功能. [LuatOS ESP32C3-CORE board documentation](https://wiki-zh.luatos.org/chips/esp32c3/board.html)
- BOOT pin and boot modes / BOOT 引脚与启动模式. [Espressif ESP32-C3 boot mode selection](https://docs.espressif.com/projects/esptool/en/latest/esp32c3/advanced-topics/boot-mode-selection.html)
- Bench pin configuration and tachometer implementation / 台架引脚配置与测速实现. [HardwareConfig.h](../firmware/FanFourWire/HardwareConfig.h) · [Tachometer.cpp](../firmware/FanFourWire/Tachometer.cpp)
