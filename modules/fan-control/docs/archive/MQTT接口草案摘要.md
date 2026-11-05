# MQTT接口草案摘要（暂缓、未实现）

整理：2026-11-04。用户已确定未来使用MQTT，不开发HTTP；本周没有Remote对接需求。原长篇草案压缩保留设计方向，未冻结为组间协议，不用于当前操作。

## 已对齐的语义

- 请求等级为整数0～100；0停止，1～100映射到硬件稳定运行范围。
- 不增加enabled字段；等级不等于RPM或风量。
- 通信适配层只校验、提交FanController、回报状态，不直接操作PWM。
- debug与remote控制权互斥，切换先停止并清空旧目标；本地!可跨模式停止。
- 当前没有MQTT连接、JSON解析、request_id去重、网络命令超时或重连实现。

候选请求：

```json
{"request_id":"group-a-001","level_percent":60}
```

request_id用于关联处理结果；新意图新ID，丢回执重试同一ID。同ID不同内容应拒绝，相同内容不重复执行或恢复已失效的旧运行目标。缓存容量、时效与重启边界待定。

## 未确认的建议

主题根拟为 `<PREFIX>/<NODE_ID>`，后缀候选：
- `/command` 设置等级，禁止retain运行命令；
- `/result` 返回关联request_id的处理结果；
- `/state` 状态快照；
- `/get` 请求新状态；
- `/availability` 在线/离线及遗嘱。

QoS、retain细节、Broker版本与客户端库都未冻结。结果对象拟包含request_id、ok、code、applied和state；state拟包含mode、phase、level_percent、target_raw_percent、output_raw_percent、driver_ready、rotation_feedback。原始调试等级拟用null；applied仅表示软件接受目标，不表示确认机械转动。

错误候选：INVALID_JSON、INVALID_REQUEST、INVALID_VALUE、MODE_CONFLICT、INVALID_CONFIG、DRIVER_FAULT、REQUEST_ID_CONFLICT、DUPLICATE、EXPIRED、STALE_SESSION。

网络策略建议为remote检测断线或运行超时后停止、重连不恢复旧目标；debug不因网络事件覆盖本地输出。具体超时、刷新规则与重连控制权未确认。

禁止保留command或清理会话不能独自保证消息新鲜度；后续需选择时间有效期或会话新鲜度机制，不能只凭新request_id判断旧命令有效。重复投递不得反复启动助推。

## 恢复开发时需确认

Broker地址/端口、TLS与认证方式、Wi-Fi连接方式、节点ID与主题、MQTT版本、QoS、命令有效期、运行超时、去重边界、断线停止和重连策略。凭据放私有配置，不写共享文档。

参考：[OASIS MQTT 3.1.1](https://docs.oasis-open.org/mqtt/mqtt/v3.1.1/os/mqtt-v3.1.1-os.html)。当前草案不代表已完成Node-RED调用或在线验收。
