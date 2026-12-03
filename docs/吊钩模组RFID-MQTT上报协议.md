# 吊钩模组 RFID-MQTT 上报协议

## 0. 文档版本

| 版本号 | 时间 | 作者 | 说明 |
| --- | --- | --- | --- |
| V1.0.0 | 2026-11-23 | 研发团队 | 首次按实现完整整理；适用于 A6 协议版本 `0x01`。 |
| V1.1.0| 2026-11-23 | 研发团队 | A6 协议升级至 V1.2（`0x12`）；全部多字节字段统一为大端。 |
| V1.1.1 | 2026-11-23 | 研发团队 | 调整为对外接口文档，删除设备内部实现说明。 |

> 本文面向 MQTT 平台、上位机及联调人员，描述吊钩模组主动上报 RFID 标签数据的外部接口。本文中的“文档版本 V1.2”与报文中的“协议版本 V1.2（`0x12`）”是两个独立概念。

## 1. 概述

吊钩模组在固定时间窗口内按 4 字节 UID 聚合 RFID 标签数据，并向 MQTT Broker 发布 0xA6 二进制报文。

- 数据提供方：吊钩模组。
- 数据接收方：订阅 RFID Topic 的 MQTT 平台或上位机。
- 方向：设备到平台，单向主动上报。
- 上报内容：标签 UID、RSSI 和低电量标志。
- 上报方式：每个窗口发布一帧；窗口内没有标签时也发布空窗口帧。
- 协议边界：一个 MQTT Payload 对应一帧完整 0xA6 报文，从 `0xA6` 开始，以 CRC16 两字节结束。

本协议不提供应用层请求、响应或 ACK。MQTT QoS 只描述 MQTT 链路的交付级别，不代表业务系统已经解析或接受报文。

## 2. 传输参数

| 项目 | 定义 |
| --- | --- |
| 传输协议 | MQTT |
| MQTT 方向 | 设备发布，平台订阅 |
| Payload 类型 | 二进制；不是 JSON、文本或十六进制字符串 |
| Topic 格式 | `ai_safety/<device>/rfid/hook/server` |
| MQTT QoS | `2` |
| MQTT Retain | `0`，不保留 |
| 应用层帧标识 | `0xA6` |
| 协议版本 | V1.2，编码为 `0x12` |
| 上报周期 | 5 秒 |
| 单帧标签数 | `0～10` 条 |
| MQTT Payload 长度 | `10～70` 字节 |
| 多字节整数端序 | 统一为大端：Sequence、Payload Length、UID、CRC16 均高字节先发送 |
| 完整性校验 | CRC16-CCITT，覆盖除 CRC 字段自身以外的完整 A6 帧 |
| 应用层 ACK | 无 |

`<device>` 为设备标识。接入方应使用设备实际分配的 Topic，不应仅凭产品型号推导设备标识。

## 3. 完整接口表

### 3.1 MQTT 接口

| 标识 | 长度 | 数据类型 | 名称 | 说明 |
| --- | ---: | --- | --- | --- |
| `ai_safety/<device>/rfid/hook/server` | 可变 | MQTT 二进制 Payload | RFID 标签窗口上报 | 每个上报窗口一帧 A6 报文；QoS 2，Retain 0。 |

### 3.2 A6 完整帧

| 字节偏移 | 长度（字节） | 数据类型 | 字段 | 说明 |
| ---: | ---: | --- | --- | --- |
| `0` | 1 | `uint8` | Magic | 固定为 `0xA6`。 |
| `1` | 1 | `uint8` | Version | 协议版本，当前固定为 `0x12`，表示 V1.2。高 4 位为主版本，低 4 位为次版本。 |
| `2` | 2 | `uint16` | Sequence | 大端；本次设备启动内的发送序号，范围 `0～65535`。 |
| `4` | 2 | `uint16` | Payload Length | 大端；从 Tag Count 到最后一条 Tag Record 的长度，计算式为 `2 + N × 6`，范围 `2～62`。 |
| `6` | 1 | `uint8` | Tag Count | 标签记录数 `N`，范围 `0～10`。 |
| `7` | 1 | `uint8`/位图 | Frame Flags | 帧级标志；V1.2 固定为 `0x00`。 |
| `8` | `N × 6` | 记录数组 | Tag Records | `N` 条连续标签记录，记录格式见 3.3。 |
| `8 + N × 6` | 2 | `uint16` | CRC16 | 大端；CRC 参数与覆盖范围见第 5 章。 |

完整帧长度：

```text
frame_length = 10 + N × 6
             = 6 + payload_length + 2
```

其中 `N = tag_count`。因此合法帧长度只能是 `10、16、22、…、70` 字节。

### 3.3 Tag Record 完整字段表

每条标签记录固定 6 字节，记录之间没有子帧头、子长度或分隔符。

| 记录内偏移 | 长度（字节） | 数据类型 | 字段 | 说明 |
| ---: | ---: | --- | --- | --- |
| `0` | 4 | `uint32` | UID | 大端；RFID 标签 4 字节 UID，按网络显示顺序从高字节到低字节发送。 |
| `4` | 1 | `uint8` | RSSI | 标签信号强度，单位 dB，编码范围 `0～255`。 |
| `5` | 1 | `uint8`/位图 | Flags | 标签状态标志，位定义见第 6 章。 |

V1.2 不上传读卡器地址、天线号、读卡器时间、采集时间、原始电量码或 RFID 原始校验字节。

## 4. 帧与字段说明

### 4.1 帧布局

```text
低地址                                                                 高地址
+-------+---------+-----------+----------------+-----------+-------------+----------------+--------+
| Magic | Version | Sequence  | Payload Length | Tag Count | Frame Flags | Tag Records... | CRC16  |
| 1 B   | 1 B     | 2 B, BE   | 2 B, BE        | 1 B       | 1 B         | N × 6 B        | 2 B, BE|
+-------+---------+-----------+----------------+-----------+-------------+----------------+--------+
```

`Payload Length` 不包含前 6 字节头部，也不包含末尾 2 字节 CRC；它包含 `Tag Count`、`Frame Flags` 和全部 `Tag Records`。

### 4.2 UID 编码

UID 按大端顺序发送。例如 UID `0x11025543` 编码为：

```text
11 02 55 43
```

平台建议把 UID 保存为固定 8 位十六进制字符串，保留前导零；不要按十进制字符串拼接各字节。

### 4.3 RSSI 编码

RSSI 为 1 字节无符号整数，不使用缩放系数。例如十进制 `66` 编码为 `0x42`。

### 4.4 Sequence 规则

1. 设备每次启动后，首个上报帧使用序号 `0`。
2. 每上报一帧，序号加 1。
3. 序号为 16 位无符号整数，从 `65535` 自然回绕到 `0`。
4. Sequence 不是跨重启的全局消息 ID，也不是 MQTT Broker 的确认号。
5. 平台可结合设备 Topic、Sequence 和接收时间识别短时重复或乱序，但不得仅凭 Sequence 做永久去重。

## 5. CRC16 校验

| 参数 | 定义 |
| --- | --- |
| 算法 | CRC16-CCITT |
| 多项式 | `0x1021` |
| 初始值 | `0x0000` |
| 输入反转 | 否 |
| 输出反转 | 否 |
| 结果异或值 | `0x0000` |
| 计算起点 | Magic，偏移 `0` |
| 计算终点 | 最后一条 Tag Record 的最后一个字节；空窗口时为 Frame Flags |
| 排除字段 | 末尾 CRC16 自身 |
| 发送字节序 | 大端，高字节在前 |

参考实现：

```c
uint16_t rfid_crc16_ccitt(const uint8_t *data, size_t length)
{
    uint16_t crc = 0x0000;

    for (size_t i = 0; i < length; ++i) {
        crc ^= (uint16_t)data[i] << 8;
        for (unsigned int bit = 0; bit < 8; ++bit) {
            crc = (crc & 0x8000) != 0
                ? (uint16_t)((crc << 1) ^ 0x1021)
                : (uint16_t)(crc << 1);
        }
    }
    return crc;
}
```

接收方按大端组合收到的 CRC：

```text
crc_received = (crc_high << 8) | crc_low
```

再与覆盖 `frame[0..frame_length-3]` 的计算结果比较。

## 6. 位图与枚举

### 6.1 Frame Flags

| 位 | 名称 | V1.2 取值 | 接收方处理 |
| ---: | --- | --- | --- |
| bit0～bit7 | Reserved | 全部为 `0` | 任一位为 `1` 表示当前版本不支持，整帧拒绝。 |

### 6.2 Tag Flags

位编号从最低有效位 bit0 开始。

| 位 | 名称 | `0` | `1` | 接收方处理 |
| ---: | --- | --- | --- | --- |
| bit0 | Low Battery | 未判定为低电量 | 低电量 | 使用 `(flags & 0x01) != 0` 提取。 |
| bit1～bit7 | Reserved | 当前合法值 | 保留 | V1.2 发送端置 0；接收方发现非 0 时不得赋予业务含义。 |

bit0=`0` 表示未报告低电量，bit0=`1` 表示低电量。该字段不提供电压值、电量百分比或电池健康状态。

## 7. 报文示例

示例中的空格仅用于阅读，不属于实际 Payload。

### 7.1 空窗口

条件：Sequence=`0`，Tag Count=`0`。

```text
A6 12 00 00 00 02 00 00 3F DA
```

| 字节 | 含义 |
| --- | --- |
| `A6` | Magic |
| `12` | Version=`0x12`，表示 V1.2 |
| `00 00` | Sequence=`0`，大端 |
| `00 02` | Payload Length=`2`，大端 |
| `00` | Tag Count=`0` |
| `00` | Frame Flags=`0` |
| `3F DA` | CRC16=`0x3FDA`，大端发送 |

### 7.2 单标签，未判定为低电量

条件：Sequence=`1`，UID=`0x11025543`，RSSI=`66 dB`，Flags=`0x00`。

```text
A6 12 00 01 00 08 01 00 11 02 55 43 42 00 16 4B
```

其中 Tag Record 为：

```text
11 02 55 43 42 00
|----------|  |  |
   UID       RSSI Flags
```

CRC16 数值为 `0x164B`，报文中按大端 `16 4B` 发送。

### 7.3 单标签，低电量

仅将上一示例的 Tag Flags 改为 `0x01`：

```text
A6 12 00 01 00 08 01 00 11 02 55 43 42 01 06 6A
```

CRC16 数值为 `0x066A`，报文中按大端 `06 6A` 发送。

## 8. 接收方解析与校验

建议按以下顺序处理每个 MQTT Payload：

1. 确认 Payload 为二进制，并保留 MQTT Topic 与平台接收时间。
2. 检查实际长度至少为 10 字节且不超过 70 字节。
3. 检查 `magic == 0xA6`。
4. 检查 `version == 0x12`；未知版本不得按 V1.2 强制解析。
5. 按大端读取 Payload Length 和 Sequence。
6. 检查 `tag_count <= 10`。
7. 检查 `payload_length == 2 + tag_count × 6`。
8. 检查 `actual_length == 6 + payload_length + 2`。
9. 检查 Frame Flags 为 `0x00`。
10. 对 Tag Flags 的 bit1～bit7 做保留位检查或告警，不赋予未知含义。
11. 校验 CRC16；失败时整帧丢弃，不输出部分标签。
12. 从偏移 8 开始，每 6 字节解析一条 Tag Record。

推荐校验条件：

```text
10 <= actual_length <= 70
magic == 0xA6
version == 0x12
tag_count <= 10
payload_length == 2 + tag_count * 6
actual_length == 6 + payload_length + 2
frame_flags == 0x00
crc_received == crc_calculated
```

接收方应记录原始 Payload、Topic、接收时间、Sequence 以及拒绝原因，便于区分版本错误、长度错误、保留位错误和 CRC 错误。解析失败不得复用上一次成功帧的 Tag Count 或标签数组。

## 9. 产品参数

以下为当前产品的默认接入参数。实际部署时以设备分配的 Topic 为准。

| 产品 | 默认设备标识 | 默认 MQTT Topic | 上报周期 | QoS | Retain | 最大标签数 |
| --- | --- | --- | ---: | ---: | ---: | ---: |
| 产品 18 | `ais504` | `ai_safety/ais504/rfid/hook/server` | 5 秒 | 2 | 0 | 10 |
| 产品 101 | `ais503` | `ai_safety/ais503/rfid/hook/server` | 5 秒 | 2 | 0 | 10 |
