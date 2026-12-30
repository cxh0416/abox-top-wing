先读并遵守[上级 A-Box 公共规则](../AGENTS.md)。

- 产品标识 `top_flying_wing`。在 `main` 维护一套源码，按 `TOP_WING_PROJECT=zt|lj`（默认 `zt`）和 `ABOX_BOARD_VERSION=v1|v2` 构建。能力只在 [wing_variant.h](app/Core/User/Inc/wing_variant.h) 派生，禁止按 Git 分支或运行时配置推断项目。
- MQTT V4 正文在 [abox-mqtt-contracts](https://github.com/cxh0416/abox-mqtt-contracts)，本仓维护厂商 CAN 实现。飞翼固定 500 kbps，收发均用扩展帧 `0x1`、DLC 8。
- 中天 `zt` 固定 CAN2，CAN1 接 WL300D。每 3 秒空闲检查限位和停稳，保留 `RS` 单次锁存、防夹 `MO` 回退、共用报警和 OUT2/3 电源控制。仅中天声明 `device_power`，已保存凭据必须启用 TLS。
- 乐聚 `lj` 默认 CAN2，可选 CAN1。空闲不轮询，不发 `RS` 或 `MO`，不使用复位锁存。保留已保存的明文 MQTT 凭据。仅 STM32 初始化时置高 OUT3，GD32 沿用原板级默认，电平须实测。
- 换向前必须发 `stop` 并收到已停止反馈。升降需可信授时，`stop` 不受授时限制。
- 启动前两次 `RD` 停止预检间静默 250 ms，再读 `RL` 限位。运行中每 100 ms 读反馈，到位、超时、故障或冲突时发一次 `ST`。
- Boot 起点 `0x08000000`，App `0x08008000..0x0803DFFF`，Boot State A/B `0x0803E800`、`0x0803F000`。
- Full 含匹配的 Boot State，写至 `0x0803F7FF`，保留配置页 `0x0803F800`。线刷覆盖恢复页 `0x0803E000`，先确认无待恢复事务。OTA 只用 App。
- 在仓库根执行 `cmake -S tests -B build/host -G Ninja`、`cmake --build build/host`、`ctest --test-dir build/host --output-on-failure`，一次覆盖两个项目。Windows 可用 `tools/test_host.ps1`，V4 预检分别执行 `tools/test_v4.ps1 -Project zt|lj -ServiceRoot <路径>`。
- [配对打包](README.md#构建与验证)用 `tools/build_paired_release.py --project zt|lj`。V1/GD32 与 V2/STM32 只接受本项目的 `-v1/-gd` 与 `-v2/-st` 组合，禁止无项目标签版本。正式包分别替换 `dist/zt/` 或 `dist/lj/`，不得跟踪 `dist/` 或更改平台冻结 Boot。
