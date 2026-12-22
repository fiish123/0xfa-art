# 固件与 NT3H2111 I²C 驱动

返回 [项目主页](../README.md) · [硬件说明](../hardware/README.md)

本固件使用 ESP8266 作为外部 I²C 编程器，将 **NT3H2111（NTAG I²C plus，1 kB）**
格式化为 NFC Forum Type 2 Tag，并写入单条 URI NDEF 记录：

```text
https://ctf.redrock.team
```

写入完成后可断开 ESP8266，卡片由手机 NFC 场供电即可工作。

## 驱动文件

| 文件 | 说明 |
| --- | --- |
| `include/nt3h2111.h` | 驱动接口 |
| `src/nt3h2111.cpp` | I²C 块读写、CC 格式化、NDEF URI 读写 |
| `src/main.cpp` | 上电探测、按需写入、回读验证 |

## 接线

### 通过 0xfa art 测试点

| 测试点 | 网络 | ESP8266 |
| --- | --- | --- |
| `TP1` | VCC | 3.3 V |
| `TP2` | SDA | GPIO4（NodeMCU D2） |
| `TP3` | SCL | GPIO5（NodeMCU D1） |
| `TP4` | GND | GND |

板卡没有 I²C 上拉电阻，需在外部将 `SDA`、`SCL` 各通过约 4.7 kΩ 电阻上拉到 3.3 V。
`VCC` 工作范围为 1.67 V–3.6 V，不要接 5 V。

### 直接连接 NT3H2111（XQFN8）

| XQFN8 引脚 | 连接 |
| --- | --- |
| 1 `LA` | 13.56 MHz 天线线圈一端 |
| 2 `VSS` | GND |
| 3 `SCL` | ESP8266 GPIO5 |
| 4 `FD` | 不用，可悬空 |
| 5 `SDA` | ESP8266 GPIO4 |
| 6 `VCC` | 3.3 V |
| 7 `VOUT` | 不用可悬空；若使用能量收集则按手册接电容 |
| 8 `LB` | 13.56 MHz 天线线圈另一端 |

`LA`/`LB` 不能当作 I²C 使用。XQFN8 底部中央金属区在手册中标注
`not for soldering`，不要焊接或接地。

## 编译与烧录

```bash
pio run
pio run -t upload
```

`platformio.ini` 中已配置 `monitor_speed = 115200`。串口正常输出示例：

```text
NT3H2111 I2C NDEF demo
NDEF already contains the target URL
NFC URL: https://ctf.redrock.team
Ready; tap a phone on the antenna
```

## 工作流程

1. `Wire.begin(4, 5)` 初始化 I²C，速率 100 kHz（芯片最高支持 400 kHz）。
2. `tag.begin()` 读取块 0，确认芯片在默认地址 `0x55` 应答。
3. 检查 CC 并读取已有 NDEF URI；如果已经是目标 URL，则不重写 EEPROM。
4. 否则 `tag.writeUri("https://ctf.redrock.team")`：
   - 需要时把 CC 写成 `E1 10 6D 00`；
   - 把 NDEF TLV + URI 记录写入用户区（I²C 块 1 起）。
5. 读回验证并调用 `tag.releaseI2cLock()` 清除 `I2C_LOCKED`，让 NFC 侧立即访问。
6. `loop()` 不轮询 I²C，避免长期占用总线仲裁锁。

## 驱动 API

```cpp
NT3H2111 tag(Wire);                       // 默认 7 位地址 0x55

tag.begin();                              // 探测芯片
tag.isNdefFormatted();                    // 检查 CC
tag.formatNdef();                         // 写 CC，保留地址/UID/锁位
tag.writeUri("https://ctf.redrock.team"); // 自动格式化并写 URI
tag.readUri(url, sizeof(url));            // 读回 URI
tag.clearNdef();                          // 清空为 03 00 FE

uint8_t data[16];
tag.readBlock(0x01, data);                // 16 字节块读
tag.writeBlock(0x01, data);               // 16 字节块写（自动等 5 ms）
tag.releaseI2cLock();                     // 释放 NS_REG.I2C_LOCKED
```

`writeUri()` 支持 `https://`、`http://`、`https://www.`、`http://www.`、
`tel:`、`mailto:` 这些 URI 前缀；其它字符串按无前缀 URI 写入。

## 写入后的实际数据

以目标 URL 为例：

```text
CC (块 0, byte 12..15):  E1 10 6D 00
块 1:  03 15 D1 01 11 55 04 63 74 66 2E 72 65 64 72 6F
块 2:  63 6B 2E 74 65 61 6D FE 00 00 00 00 00 00 00 00
```

解析：

- `03 15`：NDEF Message TLV，长度 21 字节。
- `D1 01 11 55`：短记录、well-known、类型 `U`，payload 17 字节。
- `04`：URI RTD 前缀 `https://`，所以记录内容是
  `https://` + `ctf.redrock.team`。
- `FE`：TLV 终止符；其后的旧数据不会被 NDEF 解析。

修改 `src/main.cpp` 中的 `kUrl` 即可更换目标网页，重新上电会自动覆盖旧记录；
也可以在自己的代码里随时调用 `writeUri()` / `clearNdef()`。

## 按手册核对过的关键点

- **块大小**：I²C 操作固定为 16 字节一块；I²C 块 1 对应 NFC page 4。
- **CC 出厂值**：手册说明 CC 出厂为 `00 00 00 00`，必须由用户初始化；
  1k 版本使用整个 Sector 0 时手册 Table 8 给出 `E1 10 6D 00`。
- **块 0 布局**：byte 0 是 I²C 地址，读回恒为 `04h`；byte 1–6 是 UID1–6，
  byte 7 是 SAK，byte 8–9 是 ATQA，byte 10–11 是静态锁字节，byte 12–15 是 CC。
- **地址陷阱**：不能把块 0 读出的内容原样写回，否则 byte 0 的 `04h` 会把
  7 位 I²C 地址改成 `02h`。驱动显式写回当前地址左移一位（默认地址写 `AAh`），
  同时保留 UID/SAK/ATQA/锁字节。
- **读时序**：块读必须是 `Start -> 写地址 -> MEMA -> Stop -> Start -> 读地址
  -> 16 字节 -> Stop`；不是 Repeated Start。驱动按 Figure 18 执行。
- **写时序**：必须正好是 `MEMA + 16 字节`，Stop 触发 EEPROM 编程；
  写后至少等待 4.5 ms，驱动固定等待 5 ms。
- **仲裁锁**：读完/写完不释放 `I2C_LOCKED` 时，NFC 侧要等约 20 ms 看门狗超时。
  驱动提供 `releaseI2cLock()`，通过 `FEh/REGA 06h` 清 NS_REG bit 6。
- **容量**：NT3H2111 是 1 kB EEPROM；用户区为 I²C 块 1–55 的全部 16 字节加
  块 38h 的前 8 字节，共 888 字节。`readUri()` 最多读 17 块，足够单条 URI 记录。
- **范围**：本驱动只做 NDEF 可擦写标签；不包含密码认证、读写锁、SRAM 镜像、
  pass-through 或 2k 版本（NT3H2211）的 Sector 1 布局。能量收集由硬件电路完成。

## 注意事项

- 不要在手机正在读写 NFC 时通过 I²C 编程；射频侧先占用存储时，I²C 块访问会 NACK，
  此时 `writeUri()` 返回失败，重新上电再试即可。
- `readBlock()` 会一次性读完 16 字节，`writeBlock()` 必须一次写满 16 字节，
  这是芯片的硬性帧格式，不能用任意长度 I²C 读写替代。
- 示例只在启动时写一次；若每次都强制擦写会消耗 EEPROM 寿命（手册标称 50 万次）。
- 手机是否能直接打开还取决于 URL 本身可访问；NFC 只负责把 URL 交给系统。

## 许可

本目录下的固件与文档同样采用 [CC BY-NC-SA 4.0](../LICENSE)，仅限非商业使用。
