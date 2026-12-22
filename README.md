# 0xfa art

**Redrock CTF 2026 · NT3H2111 NFC 艺术卡片**

立绘 / 设计：[lianshu18](https://github.com/lianshu18)

一个基于 NXP **NT3H2111W0FHKH**（NTAG I²C plus，1 kB）的 13.56 MHz NFC 卡片项目。
手机 NFC 靠近卡片后会读取预先写入的 NDEF URI 记录并打开：

**https://ctf.redrock.team**

卡片利用 NFC 场在 `VOUT` 上收集能量，并通过 500 Ω 电阻点亮板载黄色 LED。
项目包含 JLCEDA Pro 工程、可直接下单的 Gerber，以及用于通过 I²C 格式化/写入
NT3H2111 的 ESP8266 PlatformIO 固件。

![0xfa art PCB](docs/images/board.webp)

> 卡片硬件本身**没有** ESP12F。ESP8266 仅作为外部 I²C 编程器，通过板上的
> `TP1`–`TP4` 测试点连接，用于预置 URL。

## 特性

- **NFC Forum Type 2 Tag**：NT3H2111，1 kB EEPROM，I²C 侧按 16 字节块访问。
- **能量收集**：`VOUT` 外接 220 nF 电容并驱动 LED。
- **完整硬件资料**：JLCEDA Pro 工程 + 直接可用的 Gerber ZIP。

## 仓库结构

```text
.
├── include/                       # NT3H2111 I²C/NDEF 驱动头文件
├── src/                           # ESP8266 写入固件 + 驱动实现
├── platformio.ini                 # PlatformIO / ESP-12E 配置
├── hardware/
│   ├── README.md                  # 硬件说明与器件清单
│   ├── jlceda/0xfa-art.epro2      # JLCEDA Pro 工程文件
│   └── gerber/
│       └── 0xfa_art_PCB1_20261217_174616.zip  # 可直接下单的 Gerber
├── docs/
│   ├── firmware.md                # 固件、接线和 I²C 协议细节
│   └── images/                    # 原理图与 PCB 预览图
├── LICENSE                        # CC BY-NC-SA 4.0
└── README.md
```

## 硬件

![原理图](docs/images/schematic.webp)

| 器件 | 说明 |
| --- | --- |
| `U1` | NT3H2111W0FHKH，XQFN-8（1.6 mm × 1.6 mm） |
| `C1` | 220 nF，VOUT 储能/去耦电容 |
| `C2` | 30 pF，天线调谐电容 |
| `R1` | 500 Ω，LED 限流电阻 |
| `LED1` | 黄色 0402 LED，由 VOUT 驱动 |
| `TP1`–`TP4` | VCC / SDA / SCL / GND 测试点 |

板卡版本为 **V1.0**，工程标题 `0xfa art`，原理图创建于 2026-11-11。
详细设计文件、测试点定义和 Gerber 说明见 [hardware/README.md](hardware/README.md)。

## 固件

固件面向 ESP8266（PlatformIO `esp12e` 环境），默认使用：

| 0xfa art 测试点 | ESP8266 |
| --- | --- |
| `TP1` / VCC | 3.3 V |
| `TP2` / SDA | GPIO4（NodeMCU D2） |
| `TP3` / SCL | GPIO5（NodeMCU D1） |
| `TP4` / GND | GND |

`SDA`、`SCL` 需要约 4.7 kΩ 外部上拉到 3.3 V；不要使用 5 V。

```bash
pio run
pio run -t upload
```

启动时固件会检查芯片、CC 和已有 URI；如果已经是目标 URL 则跳过写入，避免
不必要的 EEPROM 擦写。串口正常输出：

```text
NT3H2111 I2C NDEF demo
NDEF already contains the target URL
NFC URL: https://ctf.redrock.team
Ready; tap a phone on the antenna
```

更换 `src/main.cpp` 中的 `kUrl` 即可修改目标网页。
驱动 API、NDEF 字节布局和 I²C 时序说明见 [docs/firmware.md](docs/firmware.md)。

## 许可

Copyright (c) 2026 fiish123.

本项目采用 **Creative Commons Attribution-NonCommercial-ShareAlike 4.0
International（CC BY-NC-SA 4.0）**：允许非商业的复制、修改和再分发，
要求保留署名并以相同许可共享，**禁止商业使用**。
商业授权请联系作者。完整条款见 [LICENSE](LICENSE)。

NXP 的 NT3H2111 数据手册受 NXP 版权保护，不随本仓库分发；
可从 [NXP 官方 PDF](https://www.nxp.com/docs/en/data-sheet/NT3H2111_2211.pdf) 获取。

## 贡献者

- [fiish123](https://github.com/fiish123)
- [lianshu18](https://github.com/lianshu18)
