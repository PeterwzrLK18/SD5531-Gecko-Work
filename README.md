# SD5531 Gecko Work — Group 5

按模块组织的SD5531小组项目仓库。每个模块在自己的目录内保存代码、接线、配置和测试记录；整机架构与组间约定放在根目录docs中。

## 模块

| 目录 | 内容 | 状态 |
| --- | --- | --- |
| [fan-control](modules/fan-control/README.md) | ESP32-C3 双路 12 V 四线风扇控制 | 已有源码与测试记录，仍有硬件待测项 |
| [sensor](modules/sensor/README.md) | 传感器模块预留目录 | 待成员提交，尚无实现 |
| [motion](modules/motion/README.md) | 运动模块预留目录 | 待成员提交，尚无实现 |

传感器和运动目录目前只有说明，不代表已经实现相关功能。其他模块可以按同样方式添加。

## 仓库结构

```text
.
├─ README.md
├─ AGENTS.md
├─ .gitignore
├─ modules/
│  ├─ fan-control/
│  │  ├─ README.md
│  │  ├─ AGENTS.md
│  │  ├─ firmware/
│  │  └─ docs/
│  ├─ sensor/README.md
│  └─ motion/README.md
└─ docs/
   ├─ README.md
   └─ 协作约定.md
```

## 风扇模块入口

在 Arduino IDE 打开 [FanFourWire.ino](modules/fan-control/firmware/FanFourWire/FanFourWire.ino)。台架诊断使用 [FanSwapTest.ino](modules/fan-control/firmware/FanSwapTest/FanSwapTest.ino)。

板卡配置、PWM 与 TACH 接线、串口命令及验证范围见[风扇模块使用说明](modules/fan-control/README.md)。

## 协作与版本

模块放目录，开发修改放分支，通过Pull Request合并到main。不要为每个模块建立一个永久独立、无法共同使用的代码版本。具体步骤见 [协作约定](docs/协作约定.md)。

`main` 保存当前交付版本，`Dual-Fan2N3904` 保留上一版四线风扇固件。

## 本地资料与共享范围

仓库不包含本机同级“资料”目录中的参考PDF和图片，也尚未包含EasyEDA原理图工程。当前接线说明在风扇模块文档内；可复用或可公开的硬件设计文件确认后再加入对应模块，整机设计放根docs中。

保留测试证据，未执行的测试标为待测。凭据放本机私有配置，共享示例提供占位值，遵守根.gitignore规则。
