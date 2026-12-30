先读并遵守[上级 A-Box 公共规则](../AGENTS.md)。

- 产品标识 `top_flying_wing`。MQTT V4 正文在 [abox-mqtt-contracts](https://github.com/cxh0416/abox-mqtt-contracts)，本仓维护厂商 CAN 实现。
- 飞翼固定 CAN2、500 kbps，CAN1 接 WL300D。空闲每 3 秒检查限位和停稳。收发均用扩展帧 `0x1`、DLC 8。
- 换向前必须发 `stop` 并收到已停止反馈。升降需可信授时，`stop` 不受授时限制。
- 启动前两次 `RD` 停止预检间静默 250 ms，再读 `RL` 限位。运行中每 100 ms 读反馈，到位、超时、故障或冲突时发一次 `ST`。
- Boot 起点 `0x08000000`，App `0x08008000..0x0803DFFF`，Boot State A/B `0x0803E800`、`0x0803F000`。
- Full 含匹配的 Boot State，写至 `0x0803F7FF`，保留配置页 `0x0803F800`。线刷覆盖恢复页 `0x0803E000`，先确认无待恢复事务。OTA 只用 App。
- 回归用 `tools/test_host.ps1`，V4 预检用 `tools/test_v4.ps1 -ServiceRoot <device-ota-service 路径>`。
- `tools/build_release.ps1` 按板型配对冻结 Boot，V1/GD32、V2/STM32 正式后缀分别为 `-zt-v1`、`-zt-v2`。
