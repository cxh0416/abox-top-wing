# 顶飞翼 A-BOX 内部运维协议 1.3

内部资料，不作为业务对接协议对外交付。

文档修订：1.3（文件名保留 `1.0` 以兼容既有引用）

适用于 `main` 的中天和乐聚变体。运行版本以设备 `get_info` 的 `data.result.fwVersion` 为准。

接口兼容起点：`top-flying-wing-1.0.0`

产品标识：`top_flying_wing`

**目录**

- [1. 协议定位](#1-协议定位)
- [2. 通用约定](#2-通用约定)
  - [2.1 Topic](#21-topic)
  - [2.2 请求结构](#22-请求结构)
  - [2.3 响应结构](#23-响应结构)
  - [2.4 重复投递](#24-重复投递)
- [3. 内部配置与查询](#3-内部配置与查询)
  - [3.1 查询设备信息](#31-查询设备信息)
  - [3.2 获取内存日志](#32-获取内存日志)
  - [3.3 清空内存日志](#33-清空内存日志)
  - [3.4 受控重启](#34-受控重启)
  - [3.5 受控修改 TLS MQTT 配置](#35-受控修改-tls-mqtt-配置)
- [4. 增量运行日志](#4-增量运行日志)
- [5. Boot V2 OTA](#5-boot-v2-ota)
  - [5.1 请求](#51-请求)
  - [5.2 执行和响应语义](#52-执行和响应语义)
  - [5.3 安装状态](#53-安装状态)
- [6. 平台安全要求](#6-平台安全要求)
- [7. TLS 与内部授时](#7-tls-与内部授时)

## 1. 协议定位

本文档描述 OTA 平台与顶飞翼 A-BOX 固件之间已经实现的内部运维接口，包括设备信息、内存日志、受控重启、VID/MQTT 配置和 Boot V2 OTA。

这些接口使用 `/internal/*` Topic，只供受控运维平台使用，不属于 [A-BOX 飞翼设备业务协议 V4](https://github.com/cxh0416/abox-mqtt-contracts/blob/release/docs/protocols/A-BOX飞翼设备业务协议-V4.0.md) 中的公共业务接口。业务平台使用 V4 的公共入口，内部运维报文继续使用 `version="2.0"`，不得通过内部运维接口替代业务控制。

当前固件没有格口映射、试开通道、锁板、RS485 或旧桌面上位机接口。

## 2. 通用约定

### 2.1 Topic

`{deviceId}` 为设备当前 VID，按平台登记值原样替换。

| 方向 | 用途 | Topic | QoS | Retain |
|---|---|---|---:|---:|
| 平台 → A-BOX | 内部配置和查询 | `/zxwl/abox/{deviceId}/internal/config` | 1 | 否 |
| A-BOX → 平台 | 内部配置响应 | `/zxwl/abox/{deviceId}/internal/config/resp` | 1 | 否 |
| 平台 → A-BOX | Boot V2 OTA | `/zxwl/abox/{deviceId}/internal/ota` | 1 | 否 |
| A-BOX → 平台 | Boot V2 OTA 响应 | `/zxwl/abox/{deviceId}/internal/ota/resp` | 1 | 否 |
| A-BOX → 平台 | 增量运行日志 | `/zxwl/abox/{deviceId}/internal/log` | 0 | 否 |

A-BOX 只订阅自身精确的配置和 OTA 请求 Topic。内部响应优先于主动状态、心跳和日志发送；日志属于最低优先级的尽力上报。

平台发布 `/request`、`/internal/config` 和 `/internal/ota` 请求时使用 QoS 1，A-BOX 订阅这些 Topic 时也必须请求 QoS 1；订阅端不得以 QoS 0 将端到端交付等级降级。公共请求的有效期与幂等遵循 [公共 MQTT V4](https://github.com/cxh0416/abox-mqtt-contracts/blob/release/docs/protocols/A-BOX设备公共MQTT协议-V4.0.md)；内部请求仍按第 2.4 节处理重复投递。

### 2.2 请求结构

```json
{
  "version": "2.0",
  "timestamp": 1787292000000,
  "data": {
    "requestId": "952f0264-08d3-40a3-b557-767c974e23fb",
    "command": "internal_config",
    "params": {
      "action": "get_info"
    }
  }
}
```

| 字段 | 类型 | 必填 | 说明 |
|---|---|---:|---|
| `version` | String | 是 | 固定为 `2.0` |
| `timestamp` | Integer | 是 | Unix 毫秒时间戳 |
| `data.requestId` | String | 是 | 非空请求 ID，长度小于 40 字节 |
| `data.command` | String | 是 | `internal_config` 或 `ota_upgrade` |
| `data.params` | Object | 是 | 命令参数 |
| `data.product` | String | 否 | 当前内部请求为兼容既有 A-BOX V2 平台允许省略；若携带应为 `top_flying_wing` |

内部请求当前不依赖 `data.product` 做设备授权，设备身份由精确 Topic 中的 `{deviceId}` 和受控 Broker 权限确定。公共 V4 按 Topic 中的设备 ID 和 Manifest 的 `wing` 和可选 `device_power` 能力对接，不携带旧 `deviceType` 路由字段；内部身份规则不变。

### 2.3 响应结构

```json
{
  "version": "2.0",
  "timestamp": 1787292000123,
  "data": {
    "product": "top_flying_wing",
    "requestId": "952f0264-08d3-40a3-b557-767c974e23fb",
    "code": 200,
    "msg": "operation accepted",
    "result": null
  }
}
```

所有内部响应必须携带 `data.product=top_flying_wing`。平台必须同时按 Topic、`product` 和 `requestId` 关联响应，避免共享 A-BOX Broker 上不同产品的消息互相串用。

| 响应码 | 含义 |
|---:|---|
| `200` | 操作完成，或 OTA 镜像已校验并写入待安装状态 |
| `202` | MQTT 新配置试用流程已启动，最终是否保存尚未确定 |
| `4001` | 报文格式或 OTA 参数错误 |
| `4002` | 未知的内部命令或动作 |
| `4003` | OTA 下载、升降控制或配置写入保护正在占用 |
| `500` | 内部处理失败、OTA 尚未就绪、配置试用无法启动或 OTA 下载校验失败 |

无法解析 JSON、缺少有效 `data` 或缺少有效 `requestId` 时，当前固件直接丢弃报文，不保证生成错误响应。

### 2.4 重复投递

公共顶飞翼控制具有设备侧 `requestId` 去重缓存；内部运维请求当前没有同等级别的设备侧通用去重缓存。平台必须使用自身的幂等键、操作串行化和响应关联避免重复创建内部操作。OTA 处理期间由忙状态阻止并发下载，但不能据此把所有内部命令视为天然幂等。

## 3. 内部配置与查询

请求使用 `command=internal_config`，具体操作由 `params.action` 指定。

| `action` | 用途 | 当前 OTA 平台入口 |
|---|---|---|
| `get_info` | 查询设备、Boot、OTA、MQTT 和 CAN 基本信息 | 已接入 |
| `get_log` | 读取最近的内存日志快照 | 已接入 |
| `clear_log` | 清空设备内存日志 | 固件支持，平台当前不提供按钮 |
| `reboot` | 响应发布成功后受控重启 | 已接入，需二次确认 |
| `set_mqtt` | 试用并保存新的 TLS MQTT 配置 | 使用公共受控事务；普通切换保持 VID，独立 VID 变更入口可迁移身份 |

### 3.1 查询设备信息

请求：

```json
{
  "version": "2.0",
  "timestamp": 1787292000000,
  "data": {
    "requestId": "a47f4ad8-0bdc-44f2-9044-106333fc0b15",
    "command": "internal_config",
    "params": {
      "action": "get_info"
    }
  }
}
```

成功响应：

```json
{
  "version": "2.0",
  "timestamp": 1787292000123,
  "data": {
    "product": "top_flying_wing",
    "requestId": "a47f4ad8-0bdc-44f2-9044-106333fc0b15",
    "code": 200,
    "msg": "operation accepted",
    "result": {
      "vid": "TFW000001",
      "product": "top_flying_wing",
      "fwVersion": "top-flying-wing-1.1.36-zt-v2",
      "bootVersion": "abox-boot-2.3.0",
      "bootDescriptorValid": true,
      "bootApiVersion": 1,
      "bootFeatures": 15,
      "otaScheme": "boot_v2_ufs",
      "otaDownloader": "app",
      "otaCaProfile": "device-ota-rsa-v1",
      "stableSeedSource": "local_flash",
      "otaBootstrapNeedsRevision": false,
      "otaState": "CONFIRMED",
      "otaPhase": "IDLE",
      "otaReady": true,
      "otaBusy": false,
      "mqttHost": "zxwl.ntiov.com",
      "mqttPort": 19688,
      "mqttTls": true,
      "mqttTlsActive": true,
      "mqttTlsProfileId": 0,
      "mqttAuthMode": "ca",
      "maintenanceProtocols": {"mqttConfigTransaction": 1, "vidChangeTransaction": 1},
      "trustedTime": false,
      "canBus": 2,
      "canBitrate": 500000,
      "feedbackTimeoutMs": 500,
      "canSessionMode": "idle_limit_monitor"
    }
  }
}
```

`bootVersion` 只有在 Boot descriptor 校验有效时可信；平台应结合 `bootDescriptorValid` 判断。`stableSeedSource=local_flash` 表示稳定槽从当前运行 App 的本地 Flash 初始化，不依赖平台先发布一个引导 revision；因此 `otaBootstrapNeedsRevision` 固定为 `false`。`mqttTls` 表示已保存的 TLS 配置，`mqttTlsActive` 表示当前 runtime 已就绪并启用 TLS，`trustedTime` 表示公共时钟处于可信同步质量；三者不互相替代。默认视图不返回 MQTT 用户名、密码或 OTA CA 内容。

默认视图的 `data.result` 中，下列字段必填且不取 `null`。`view="mqtt"` 不返回 CAN 字段。

| 字段 | 类型 | 中天 | 乐聚 |
| --- | --- | --- | --- |
| `fwVersion` | String | 含 `-zt-` | 含 `-lj-` |
| `canBus` | Integer | `2` | `1` 或 `2`，默认 `2` |
| `canBitrate` | Integer | `500000` bit/s | `500000` bit/s |
| `canSessionMode` | String | `idle_limit_monitor`，每 3 秒启动空闲限位和停稳检查 | `remote_only_idle_silent`，完全空闲时不查询控制器 |

`canSessionMode` 描述编译时的控制策略，不能据此判断当前是否停稳。旧设备可能使用无项目标签的版本，需独立核实项目及板型。

`otaPhase` 使用大写状态字符串，当前可能为 `IDLE`、`SEEDING_LOCAL`、`WAIT_MODEM`、`RETRY_WAIT`、`PROVISIONING`、`DOWNLOADING`、`VERIFYING`、`ERROR`，以及公共 HTTPS/UFS 下载器返回的细分阶段。平台不得按旧示例使用小写 `idle` 判断状态。

### 3.2 获取内存日志

```json
{
  "version": "2.0",
  "timestamp": 1787292000000,
  "data": {
    "requestId": "b827e9f4-e3e0-40e3-bd0b-f280e66c993f",
    "command": "internal_config",
    "params": {
      "action": "get_log"
    }
  }
}
```

成功时 `data.result` 为日志字符串，不是对象或数组：

```json
{
  "version": "2.0",
  "timestamp": 1787292000123,
  "data": {
    "product": "top_flying_wing",
    "requestId": "b827e9f4-e3e0-40e3-bd0b-f280e66c993f",
    "code": 200,
    "msg": "operation accepted",
    "result": "[2026-08-21 14:00:00.000] I APP boot\r\n[2026-08-21 14:00:01.125] I MQTT connected\r\n"
  }
}
```

固件使用 32 行、每行 80 字节的 RAM 环形日志。`get_log` 响应缓冲区最多保留约 639 字节，空间不足时只返回能够完整装入的较新日志；AT 收发等高频噪声会被过滤。设备重启会清空内存日志。

### 3.3 清空内存日志

`params.action=clear_log`。成功返回 `code=200`、`result=null`。该动作只清空 RAM 日志，不删除平台已经保存的历史操作或日志记录。

### 3.4 受控重启

`params.action=reboot`。设备先排队发布 `code=200` 的 QoS 1 响应，确认响应发布完成后延迟约 200 ms 重启；极端情况下最迟约 15 秒强制重启。`200` 表示设备已接受重启，不表示重启后的心跳已经恢复，平台仍需等待新的心跳。

### 3.5 受控修改 TLS MQTT 配置

```json
{
  "version": "2.0",
  "timestamp": 1787292000000,
  "data": {
    "requestId": "ba4812fb-99cd-4ad5-917d-0fd56ed1357c",
    "command": "internal_config",
    "params": {
      "action": "set_mqtt",
      "vid": "TFW000001",
      "host": "zxwl.ntiov.com",
      "port": 19688,
      "username": "configured-by-platform",
      "password": "configured-by-platform",
      "tlsEnabled": true,
      "tlsProfileId": 0
    }
  }
}
```

当前连接和候选连接均须使用 TLS；身份保持不变。候选试运行最长 60 秒，恢复旧连接最长 90 秒。确认接受响应已发布后才试连；完成订阅、关联心跳以及配置持久化读回后才报告成功。保存失败时尝试持久恢复旧配置；无法确认恢复时阻止新的配置事务。

`get_info` 可在 `data.params` 中传入 `"view":"mqtt"`。此时只返回 VID、产品、固件版本、OTA 忙状态、MQTT 配置、已保存的用户名和运维能力，整包仍限 1024 字节。省略 `view` 可读取原完整设备信息。MQTT 视图中 `data.result.mqttCaProfile` 的值为
`"broker-rsa-v1"` 时，平台可在 `set_mqtt` 的 `data.params` 中携带同名字段及相同值，
目标优先使用 `data.result.mqttDeviceCaHost` 给出的 `mqtt.abox.ntiov.com`。当前固件也兼容 `mqtt-device.zxwl.ntiov.com` 和 `abox-mqtt.zxwl.ntiov.com`。这些域名均要求 `port=19688`、`tlsEnabled=true` 和 `tlsProfileId=0`。专用根迁移时可以同时省略 `vid`、`username`、`password`。
如果提供，这三项须同时存在，逐设备凭据保持不变。仅当主机和端口均未变化时，专用根入口才可随受控 VID 变更使用新 VID。不完整的身份、未知配置名或错误目标
按参数错误返回 `4001`。能力字段在切换前后均可读，平台通过新心跳和独立持久配置读回判定迁移结果。

`tlsEnabled` 必须为 `true`，`tlsProfileId` 必须为整数 `0`，普通切换时，示例中的其余候选字段均必填。普通 MQTT 参数切换使用当前 VID；平台独立 VID 变更入口完成身份预留和逐设备 ACL 调整后，可提交新 VID。候选使用可信域名和实际 TLS 监听端口，保持已有认证模式与逐设备凭据。事务与终态以[公共 V4 运维合同](../../platform/docs/internal/v4_common_maintenance.md)为准：先返回 `202 MQTT_CANDIDATE_TESTING`，完成订阅、心跳证明及持久化读回后返回 `200 MQTT_CONFIG_SAVED`，恢复旧 TLS 连接后返回 `500 MQTT_CANDIDATE_RESTORED`。响应丢失时平台只读核对。

升降控制未空闲或持久请求记录仍在保护期时，配置修改返回 `4003`，不会先断开连接。响应未确认时也不切换配置。

用户名和密码属于敏感配置，不得写入日志、审计详情或普通业务文档。平台 MQTT 参数由服务端已安装 TLS 目标及该设备托管凭据补齐；更改 VID 必须使用独立 VID 变更入口，不能把普通 MQTT 参数切换作为身份迁移入口。

## 4. 增量运行日志

A-BOX 在没有待发响应、心跳、状态或 OTA 工作时，从 RAM 日志队列读取一行并发布：

```json
{
  "version": "2.0",
  "timestamp": 1787292030000,
  "data": {
    "product": "top_flying_wing",
    "lines": [
      "[2026-08-21 14:00:30.000] W CAN controller feedback timeout\r\n"
    ]
  }
}
```

每次报文包含 1～6 行；有积压且没有控制/内部响应、关键状态、到期心跳或 OTA 工作时，设备每 1 秒最多尝试发送一批。日志使用 QoS 0 且不 Retain，属于最低优先级的尽力上报，不保证完整、有序或必达，也不能作为控制响应、故障状态或审计记录的替代品。

## 5. Boot V2 OTA

设备完成 EC800、CA 和 UFS 初始化后，会在 Boot State 为 `NORMAL` 或 `CONFIRMED` 时检查稳定槽。稳定槽缺失，或其版本、大小、CRC32 与当前运行 App 不一致时，App 从本地 Flash 将当前镜像写入 UFS 稳定槽，期间 `otaPhase=SEEDING_LOCAL`。校验完成后写入 `CONFIRMED` 稳定记录，不产生 `INSTALL_PENDING`，也不因这次初始化主动重启。该流程是本地回滚基线初始化，不是平台 OTA 任务。

### 5.1 请求

平台向 `/zxwl/abox/{deviceId}/internal/ota` 发送下列格式的请求。示例针对中天 V2，大小和 CRC32 仅展示字段格式，实际值须从同一份已验证的 App 清单取得。

```json
{
  "version": "2.0",
  "timestamp": 1787292000000,
  "data": {
    "requestId": "4aeecdec-71b4-451f-bbc9-2f01c166b4a7",
    "command": "ota_upgrade",
    "params": {
      "url": "https://fw.abox.ntiov.com:20443/fw-revisions/top_flying_wing/top-flying-wing-1.1.36-zt-v2/top_flying_wing_app.bin",
      "version": "top-flying-wing-1.1.36-zt-v2",
      "size": 79708,
      "crc32": "B31A8395"
    }
  }
}
```

| 必填参数 | 类型 | 约束 |
|---|---|---|
| `data.params.url` | String | 精确匹配 `https://fw.abox.ntiov.com:20443/fw-revisions/top_flying_wing/{version}/top_flying_wing_app.bin` |
| `data.params.version` | String | `top-flying-wing-X.Y.Z-项目-板型`，三个版本段均为十进制数字，完整版本不超过 31 字节 |
| `data.params.size` | Integer | 1～221184 字节 |
| `data.params.crc32` | String | 8 位十六进制字符串，不带 `0x` |

上述字段均无默认值，不允许 `null`。目标版本的项目和板型必须同时匹配当前设备。`product` 相同不足以判断兼容性。

| 设备 | V1 / GD32 | V2 / STM32 |
| --- | --- | --- |
| 中天 | `-zt-v1` 或 `-zt-gd` | `-zt-v2` 或 `-zt-st` |
| 乐聚 | `-lj-v1` 或 `-lj-gd` | `-lj-v2` 或 `-lj-st` |

跨项目、跨板型及无项目标签的目标均不启动下载。字段格式检查失败返回 `4001`。通过字段检查后，设备忙时返回 `4003`，未就绪或启动校验拒绝时返回 `500`。

当前 OTA 只安装 App revision。公共平台 `ABox_Boot.bin` 和产品 `TopFlyingWing_Full.bin` 是工厂烧录或维修产物，不通过本 Topic 下发。

### 5.2 执行和响应语义

设备使用内置 CA 和 HTTPS，默认通过 `QHTTPGET + QHTTPREADFILE` 将镜像直写 EC800 UFS；直写不支持、连续失败或完整性校验失败时，自动回退为 1024 字节 Range 分片。随后校验长度、CRC32 和向量表。只有全部校验通过并把 Boot State 写成 `INSTALL_PENDING` 后，才返回：

```json
{
  "version": "2.0",
  "timestamp": 1787292060000,
  "data": {
    "product": "top_flying_wing",
    "requestId": "4aeecdec-71b4-451f-bbc9-2f01c166b4a7",
    "code": 200,
    "msg": "operation accepted",
    "result": null
  }
}
```

该 `200` 仅表示候选镜像已下载、校验并登记为待安装，设备随后安排重启；不表示 Boot 已完成安装，也不表示新 App 已进入 `CONFIRMED`。

下载或校验失败返回 `500`，`data.result.error` 携带设备内部错误号。此类失败响应的待发送保留时间为 45 秒。仅匹配响应 Topic、请求 ID 和成功码的确认能启动对应的重启延时，另有强制重启超时。平台应保存原始错误号用于排障，不应把它解释为公共业务响应码。

### 5.3 安装状态

`get_info` 的 `otaState` 可能为：

| 状态 | 含义 |
|---|---|
| `NORMAL` | 没有有效的 Boot V2 状态记录 |
| `INSTALL_PENDING` | App 已下载并等待 Boot 安装 |
| `INSTALLING` | Boot 正在安装候选镜像 |
| `TRIAL` | 新 App 试运行，尚未确认 |
| `CONFIRMED` | 新 App 已确认 |
| `ROLLBACK` | 试运行失败或已进入回滚流程 |

新 App 进入 `TRIAL` 后，固件必须持续运行至少 30 秒、重新连上 MQTT，并成功发送新的心跳，才写入 `CONFIRMED`。平台创建 OTA 任务时必须继续等待设备上报的新版本和 `CONFIRMED`，不得用 `/internal/ota/resp` 的 `200` 提前完成任务。

## 6. 平台安全要求

1. 内部 Topic 只能由受控运维平台和目标 A-BOX 账号访问，不向普通业务调用方开放。
2. 重启、修改 VID 和创建 OTA 任务继续受角色、在线状态、二次确认、幂等、串行化和审计规则约束。
3. 日志 Topic 不用于刷新设备在线时间；A-BOX 在线状态仍只由 `/heartbeat` 判定。
4. OTA revision 必须先在平台发布为不可变文件，再创建设备任务；发布 revision 本身不得自动创建 OTA 任务。
5. 内部接口成功不等于实物动作、Boot 跳转或真实 OTA 已验证，最终结论仍以设备心跳、版本、Boot 状态和必要的现场验收为准。

## 7. TLS 与内部授时

中天只识别带 TLS 标志的有效持久凭据。乐聚允许沿用已保存的明文 MQTT 凭据，此兼容行为不改变 `set_mqtt` 对当前和候选 TLS 连接的要求。两项目均使用平台 TLS 能力探测和凭据校验，不能在 TLS 失败后自动降级。MQTT 与 HTTPS OTA 分别使用对应 CA。

内部授时使用 `/zxwl/abox/{deviceId}/internal/time/request` 和 `/zxwl/abox/{deviceId}/internal/time/response`，接口见 [公共内部授时 V2](../../platform/docs/protocols/A-BOX内部授时协议-V2.0.md)。设备只有在当前 TLS 连接就绪后才发起和接受授时；公共组件处理请求关联、三次采样、RTT、误差和后续刷新。Broker 需要放行这两个内部 Topic，并提供对应授时服务。

CCLK 只作 TLS 启动时间，不直接满足业务有效期检查。首次可信授时尚未完成、误差超限或授时过旧时，新的升降请求返回 `4003`；停止和状态同步不依赖可信授时。新配置是否保存、业务是否可接受动作和实际是否已停止，应分别观察心跳确认、`trustedTime`、控制响应及业务状态。
