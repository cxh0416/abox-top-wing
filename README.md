# A-BOX 顶飞翼固件

产品标识固定为 `top_flying_wing`。`main` 同时维护中天和乐聚。构建时用 `TOP_WING_PROJECT` 选项目，用 `ABOX_BOARD_VERSION` 选板型。默认构建中天 V2，正式打包必须指定项目。设备启动后不能切换项目。

| 项目 | V1 · GD32F105RCT6 | V2 · STM32F105RCT6 | 空闲 CAN 模式 | V4 Profile |
| --- | --- | --- | --- | --- |
| 中天 `zt` | `-zt-v1` | `-zt-v2` | `idle_limit_monitor` | `wing 1.0`、`device_power 1.0` |
| 乐聚 `lj` | `-lj-v1` | `-lj-v2` | `remote_only_idle_silent` | `wing 1.0` |

[能力配置](app/Core/User/Inc/wing_variant.h)与[硬件适配](docs/implementation/V1-V2硬件适配.md)说明了引脚、电源和总线差异。源码默认版本号沿用中天 `1.1.36` 和乐聚 `1.1.35`。正式发布应选用未占用的版本，已发布镜像和哈希保持不变。

公共组件、完整 Boot 边界和其他产品迁移状态见 `platform/README.md`、`platform/docs/PLATFORM_CONTRACT.md`、`platform/docs/PRODUCT_MATRIX.md`。

## 结构

- `app/`：V1 GD32F105 / V2 STM32F105 App，负责 EC800、MQTT、CAN 控制器状态机和 Boot V2 OTA 下载。
- `platform/targets/stm32f105_abox_boot/`：公共平台完整 Boot 目标，只负责安装、试运行确认与回滚，不联网下载。
- `platform/targets/gd32f105_abox_boot/`：GD32 V1 独立 Boot；不得与 STM32 Boot 混用。
- `docs/vendor/`：厂家 CAN/控制器资料，仅作为设备端帧依据。
- `docs/protocols/`：按公共基础、产品业务 Profile 和内部运维接口拆分的协议文档。
- `dist/zt/{v1,v2}`、`dist/lj/{v1,v2}` 分别保存各项目最新正式配对包，整个 `dist/` 忽略。

## MQTT 接口边界

- 公共业务：顶飞翼控制、主动状态和心跳，供业务平台对接。
- 内部运维：设备信息、内存日志、受控重启、VID/MQTT 配置和 Boot V2 OTA，只供 OTA 平台使用。
- 不支持：格口映射、试开通道、锁板、RS485 和旧桌面上位机协议。

V4 接口定义见 [A-BOX 设备公共 MQTT 协议 V4](https://github.com/cxh0416/abox-mqtt-contracts/blob/release/docs/protocols/A-BOX设备公共MQTT协议-V4.0.md) 和 [A-BOX 飞翼设备业务协议 V4](https://github.com/cxh0416/abox-mqtt-contracts/blob/release/docs/protocols/A-BOX飞翼设备业务协议-V4.0.md)。两个项目都支持升降、停止、完整状态和位置采样。中天另支持 `power_on`、`power_off`，`sync_state` 返回并关联上报 `wing_status` 与 `power_status`。乐聚只同步 `wing_status`。电源命令使用新 `requestId` 时返回 `4002`，复用已有 `requestId` 且请求内容冲突时优先返回 `4006`。

`top-flying-wing-1.1.0` 使用公共 V4；旧 V3 报文和旧控制 Topic 不再作为本构建的业务入口。现有 V3 设备继续按 [飞翼业务 V3](docs/protocols/A-BOX飞翼设备业务协议-V3.0.md) 对接，平台按实际心跳的 `version` 区分。

公共通信直接复用平台的 EC800 bridge、TLS runtime、V4 请求校验/有效期、报文编码、Cloud 启动调度、重连退避和内部授时组件。新升降请求统一使用平台的持久幂等引擎及 EC800 UFS 双副本日志，飞翼只提供业务回调、存储命名空间和共享工作区；旧 Flash 记录保留只读兼容保护。TLS 通过内部 `set_mqtt` 的 `tlsEnabled` 配置，沿用 CA 校验并探测实际模组 TLS 上下文能力；内部授时仅在 TLS 连接上进行。升降需要可信授时，未完成时返回 `4003`，显式 `stop` 不受授时影响。已有 Broker 配置不会因升级被自动改写。

无有效持久凭据的空板通过 HTTPS 入网，V1 使用 `top_flying_wing_gd32f105_ec800_v1`，V2 使用 `top_flying_wing_stm32f105_ec800_v1`。审批后先试连、订阅并确认心跳，再保存和读回配置。中天只认带 TLS 标志的已保存凭据。乐聚继续识别既有明文凭据，可信内部授时和 `set_mqtt` 仍要求 TLS。

内部 Topic、TLS 配置及 OTA 状态语义见 [顶飞翼 A-BOX 内部运维协议](docs/protocols/顶飞翼A-BOX内部运维协议-1.0.md)。

## CAN

飞翼控制器使用 500 kbps、29 位扩展帧、收发 ID `0x1`、DLC 8。按量产控制器同 ID 应答校验，不能套用旧说明书中的应答 ID 加一规则。

- 中天固定 CAN2。CAN1 专接 WL300D，`WL300D_CAN_BITRATE` 默认为 `500000`，可选 `250000`。空闲每 3 秒检查 `RL` 和 `RD`，越界后按[复位保护条件](docs/implementation/飞翼控制实现与安全验收.md)决定是否发送 `RS`。防夹回退最多 20 mm。
- 乐聚 `TOP_WING_CAN_BUS` 默认为 `2`，可选 `1`，两路均为 500 kbps。完全空闲时不查询控制器，无自动复位和防夹回退。

收到上升或下降请求后执行两次 `RD` 停止预检，中间保持 250 ms 静默，再读取 `RL` 限位并启动。远程运行期间按 100 ms 周期读取反馈，普通位置样本按 200 ms、QoS 0 上报；离散状态、故障和安全停止继续使用 QoS 1。到达目标端点、反馈超时、控制器故障、运行超时或检测到控制冲突时，以单次 `ST` 收口。改变方向前，平台仍必须先明确发送 `stop` 并等待停止确认；空闲时的显式 `stop` 也执行停止确认，取得反馈后才返回成功。

## 公共依赖与协议维护

首次检出后，在仓库根目录执行 `git submodule update --init --recursive`，取得本产品已固定提交的 [A-BOX 公共平台](https://github.com/cxh0416/abox-platform)。该命令不会把平台升级到最新提交；构建使用 `platform/` 中的固定版本。

公共固件组件和 Boot 在平台仓库维护；本仓库维护产品实现、CAN 和内部运维。公共 MQTT V4 与产品业务协议统一在 [A-BOX MQTT V4 协议仓](https://github.com/cxh0416/abox-mqtt-contracts) 维护，本项目引用[协议基线 `v4-2026.11.18.1`](https://github.com/cxh0416/abox-mqtt-contracts/tree/c41d04a6074c1a09df4573d741901abe730dee80)。[协议文档中心](https://github.com/cxh0416/protocol-docs) 发布已登记的协议。

协议文档测试默认从同级目录的协议仓检出读取固定版本。协议仓位于其他目录时，设置 `ABOX_PROTOCOL_REPO` 指向其 Git 工作树。

## 构建与验证

Linux 在产品仓库根目录运行。原生主机回归一次覆盖两个项目，测试标签 `zt`、`lj` 分别标识变体，公共 Boot、V4 向量等只运行一次。

```bash
cmake -S tests -B build/host -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build/host --parallel 4
ctest --test-dir build/host --output-on-failure
```

单独编译 App 时为各项目和板型使用独立目录。下例构建乐聚 V1，使用默认 CAN2。

```bash
cmake -S app -B build/lj/v1 -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/gcc-arm-none-eabi.cmake \
  -DCMAKE_BUILD_TYPE=Release -DTOP_WING_PROJECT=lj -DABOX_BOARD_VERSION=v1
cmake --build build/lj/v1 --parallel 4
```

配对构建以 V2 版本为输入，同批 V1 使用相同数字版本和项目标签。候选目录须为本仓库内、`dist/` 外的新目录。脚本构建后自动校验，亦可独立复查配对目录或单个板型。候选仅用于验证，禁止作为正式发布或 OTA 版本。

```bash
python3 -B tools/build_paired_release.py --project zt --version top-flying-wing-1.1.36-zt-v2 --candidate build/candidate-zt
python3 -B tools/build_paired_release.py --project lj --version top-flying-wing-1.1.35-lj-v2 --candidate build/candidate-lj
python3 -B tools/verify_release.py --project zt --candidate build/candidate-zt
python3 -B tools/verify_release.py --project lj --candidate build/candidate-lj
```

正式打包使用 `python3 -B tools/build_paired_release.py --project zt --version "$V2_VERSION" --formal`，乐聚改为 `--project lj` 和对应版本。产品与平台须干净且提交指针一致。校验两块板的版本、MCU、CAN 模式、冻结 Boot、Flash 分区和 Boot State 后，仅替换 `dist/<项目>/`。分别用 `python3 -B tools/verify_release.py --project zt dist/zt` 或 `python3 -B tools/verify_release.py --project lj dist/lj` 复核。正式 OTA 前核对现场组合及同 SHA-256 的[真实台架记录](platform/docs/internal/v4_common_maintenance.md#正式-ota-的台架验收)。

版本格式为 `top-flying-wing-X.Y.Z-项目-板型`，最多 31 字节。兼容别名为 `-zt-gd/-zt-st`、`-lj-gd/-lj-st`，`-st` 配对同项目 `-gd`。构建和 OTA 都拒绝跨项目、跨板型和无项目标签的目标。仅能接收无标签版本的旧设备需另行评估迁移。

每个 `dist/<项目>/<板型>/README_FLASH.md` 标明烧录边界。Full 含 Boot、App 和匹配的 Boot State A/B，覆盖到 `0x0803F7FF`，保留 `0x0803F800` 配置页。仅擦写覆盖页，先确认 `0x0803E000` 无待恢复配置事务。OTA 只使用匹配的 `TopFlyingWing_App.bin`。

Windows 入口为 `tools/test_host.ps1`、`tools/build_release.ps1 -Project zt -FirmwareVersion <V2版本>`、`tools/build_gd_candidate.ps1 -Project lj -FirmwareVersion <V1版本>` 和 `tools/test_v4.ps1 -Project zt -ServiceRoot <路径>`。两个打包入口均生成配对包，`-Project` 可指定 `zt` 或 `lj`。

`test_v4.ps1` 使用平台统一预检，检查公共/产品回归以及实际固件报文、入网合同与服务端源码的兼容性。无保留要求的测试板必须使用公共整片擦除入口，从全空 MCU 配置开始入网验收；操作及存储边界见[平台内部接入流程](platform/docs/internal/new_product_onboarding.md#v4-统一预检与空板基线)。保留配置的升级、重启恢复另行验证。

通信主循环由公共 `ABoxAppService` 统一驱动，`wing_app_service.c` 仅绑定 UART、产品轮询和工作区准入，不另写模组恢复流程。`test_wing_app_service_zt` 和 `test_wing_app_service_lj` 编译产品适配与公共入口，验证 UART 失败、物理复位通知、幂等工作区保护及轮询顺序；按项目作为统一预检的 `LifecycleTest`，与协议报文、身份合同一起检查。

2026-10-26，标准空板 `BENCH-SW-054363` 已验证公共入口的 HTTP 故障自动恢复，恢复后保留同一入网申请，MCU 不复位；已有入网验收通过后，连续完成 OTA 到 `top-flying-wing-1.1.6`。审计任务 `44b90921-92e6-4431-a2aa-5259029e6c8d` 为 `completed`，独立查询 `ce019a14-6a3b-4726-a0f4-501e305940df` 确认目标版本、Boot `CONFIRMED`、OTA `IDLE`。公共 70 项、产品 26 项主机测试与 ARM Release 通过；本轮验证范围为通信、恢复和 OTA，未发送业务动作命令。后续常规回归保留入网配置，不重复要求审批。

本地构建和主机测试不代表 CAN 线束、终端电阻、电机、本地触摸、Boot 跳转或真实 OTA 已通过实物验收。
