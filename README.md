# SD5531 Gecko Work · 通风固件个人存档

这是 Likai Wang 在 SD5531 Team 05 项目中自行开发的通风固件的在线存档。仓库保存个人固件、编译与接线说明、测试记录，以及配套的 Node-RED 本地示例。本存档未收录队友开发的固件。历史保留的 `sensor` 和 `motion` 目录只有占位说明。

## 当前固件

| Arduino 工程 | 用途 |
| --- | --- |
| [FanFourWire](modules/fan-control/firmware/FanFourWire/FanFourWire.ino) | ESP32-C3 双路四线风扇主控 |
| [FanSwapTest](modules/fan-control/firmware/FanSwapTest/FanSwapTest.ino) | PWM 与 TACH 台架诊断 |

板卡、依赖、接线和测试范围见[风扇模块说明](modules/fan-control/README.md)。配套流程见 [Node-RED 本地示例](modules/fan-control/node-red/vent-status-flow.json)。

## 版本维护

- `main` 保存当前版本，`Dual-Fan2N3904` 保存上一版四线风扇固件。
- 每次发布固件时，同步更新本页和模块 README，记录版本或日期、主要改动、编译与硬件验证结果。板卡、依赖、接线或操作入口有变化时，一并更新说明。
- 本机 Wi-Fi 凭据和实际部署配置保存在本地。
