# 四线风扇控制

Likai Wang 在 SD5531 Team 05 项目中开发的通风固件。主控使用 ESP32-C3，控制两路 12 V 四线风扇，支持串口调速、TACH 转速反馈和 WebSocket 控制。

| Arduino 工程 | 用途 |
| --- | --- |
| [FanFourWire](firmware/FanFourWire/FanFourWire.ino) | 当前主控固件，支持 PWM、TACH、串口和 WebSocket |
| [FanSwapTest](firmware/FanSwapTest/FanSwapTest.ino) | 台架诊断，复测 PWM 和 TACH |
| [FanDebug](firmware/FanDebug/FanDebug.ino) | 早期两线风扇原型，对应 [旧版文档](docs/使用说明.md) |

## 编译和接线

- 板卡选择 **AirM2M_CORE_ESP32C3**，Arduino-ESP32 **3.3.12**，分区 **No OTA (2 MB APP / 2 MB SPIFFS)**，串口和上传速率 **115200**。
- 主控依赖 **ArduinoJson 7** 和 **WebSockets**。从上表打开相应的 `.ino` 工程并保留同目录源码。
- Fan 1 采用 GPIO8 PWM、GPIO0 TACH。Fan 2 采用 GPIO9 PWM、GPIO1 TACH。两路主控均使用 25 kHz PWM 和 2 ms TACH 静默窗口，每转按 2 脉冲估算。
- PWM 线经同相驱动级连接。ESP32、驱动板与风扇供电共地。TACH 进入 ESP32 前须兼容 3.3 V。接线后先在风扇 12 V 断开的状态下确认 ESP32 能启动。

## 串口与联网

串口监视器设置 115200、换行 LF。主控可用 `?` 查询状态、`p 2 50` 将 Fan 2 调到 50%，或用 `test 2` 扫描四档。无 Wi-Fi 配置时可以使用串口调试。

首次联网时，在 FanFourWire 目录建立本机私有的 `secrets.h`，按需定义 `VENT_WIFI_SSID`、`VENT_WIFI_PASSWORD` 和 `VENT_DEVICE_ID`。固件优先读取板上有效的 LittleFS 配置。

两套工程均已通过本次编译验证。此前台架记录验证了新 TACH 引脚的全速读数，低速误计数仍待解决。本次发布未烧录或重做硬件验证。

## Node-RED 本地示例

导入 [vent-status-flow.json](node-red/vent-status-flow.json)。示例使用 `node-red-dashboard`、`node-red-contrib-mongodb4` 和本机 MongoDB。WebSocket 默认地址为 `ws://vent00.local/ws`，可按设备编号或启动时串口输出调整。数据库默认指向 `127.0.0.1:27017`。

示例沿用原有数据入库逻辑。Fan 2 优先查找旧 GPIO13，找不到时取首个有效 TACH 通道。当前固件中 Fan 2 的唯一 TACH 输入是 GPIO1。实板联调时，可核对入库记录的引脚和转速。
