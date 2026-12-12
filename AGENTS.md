# 仓库开发约定

- 使用中文逐步协作；根目录为SD5531 Gecko Work多模块仓库。
- 各模块的源码、配置、使用说明、接线和测试记录放在modules/<模块名>/内；整机架构、共享接口与协作约定放根docs内。
- 修改模块前阅读该模块AGENTS.md（如存在）。modules/fan-control/AGENTS.md保留风扇的硬件约定、临时参数、历史测试与范围限制。
- sensor和motion当前只有占位说明，不推断其硬件、接口、负责人或完成状态。
- 保持功能解耦，关键逻辑写清原因、边界和单位。硬件阈值需讨论和实测，不将实验值当作验证结论。
- 区分软件检查、硬件观察和待测项，不把未执行测试写为通过。
- 通风模块当前使用串口和 WebSocket 控制。历史 MQTT 草案保留供参考。
- 本地仓库目录仍名为Fan Control，不擅自移动整个工作区或修改IDE外部设置。Arduino入口已迁移至modules/fan-control/firmware/FanFourWire/FanFourWire.ino。
- 根.gitignore作用于所有模块；不提交私有凭据、编译缓存或无关本机文件。
- 初始化Git、提交、推送、创建分支/标签及GitHub设置应按用户后续指令进行，本次结构整理不代表已发布。
