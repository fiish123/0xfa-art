# 硬件设计

返回 [项目主页](../README.md) · [固件说明](../docs/firmware.md)

`0xfa art` 是一张基于 NT3H2111 的 13.56 MHz NFC 艺术卡片，利用手机 NFC 场
在 VOUT 上收集能量并点亮板载 LED。

板面立绘与视觉设计由 [lianshu18](https://github.com/lianshu18) 提供。

- 项目标题：`0xfa art`
- 板卡版本：`V1.0`
- EDA：JLCEDA Pro（EasyEDA Pro）4.1.128
- 原理图创建：2026-11-11；最后更新：2026-12-17

![原理图](../docs/images/schematic.webp)

## 设计文件

| 文件 | 说明 |
| --- | --- |
| `jlceda/0xfa-art.epro2` | JLCEDA Pro 工程归档，可直接导入/打开 |
| `gerber/0xfa_art_PCB1_20261217_174616.zip` | 2026-12-17 导出的 Gerber，可直接用于下单 |

Gerber ZIP 包含：顶/底层铜皮、顶/底层阻焊、顶/底层丝印、顶/底层钢网、
板框、PTH 钻孔文件、飞针测试文件以及嘉立创下单说明。

## 电路组成

| 位号 | 参数 / 型号 | 封装 | 说明 |
| --- | --- | --- | --- |
| `U1` | NT3H2111W0FHKH | XQFN-8，1.6 × 1.6 mm | NTAG I²C plus，1 kB EEPROM |
| `C1` | GRM155R61H224KE01D，220 nF | 0402 | VOUT 储能/去耦 |
| `C2` | 30 pF | 0402 | 13.56 MHz 天线调谐 |
| `R1` | RT0402FRE07500RL，500 Ω | 0402 | LED 限流 |
| `LED1` | 黄色 LED | 0402 | 由 VOUT 能量收集供电 |
| `TP1` | VCC 测试点 | — | 编程时接 3.3 V |
| `TP2` | SDA 测试点 | — | I²C 数据 |
| `TP3` | SCL 测试点 | — | I²C 时钟 |
| `TP4` | GND 测试点 | — | 地 |

BOM 信息从 JLCEDA 工程中整理，实际采购以工程和 Gerber 为准。

### 测试点连接

| 测试点 | 网络 | ESP8266 |
| --- | --- | --- |
| `TP1` | VCC | 3.3 V |
| `TP2` | SDA | GPIO4 |
| `TP3` | SCL | GPIO5 |
| `TP4` | GND | GND |

板卡上没有 I²C 上拉电阻，外部编程时需要给 SDA/SCL 接约 4.7 kΩ 上拉到 3.3 V。
`VCC` 禁止接 5 V。

> 卡片硬件不含 MCU/ESP12F；ESP8266 只是通过测试点给 NT3H2111 写入 NDEF 的外部编程器。

## 制造与装配

1. 直接使用 `gerber/0xfa_art_PCB1_20261217_174616.zip` 下单，无需重新导出。
2. 天线为板载 13.56 MHz 线圈，C2 为天线调谐电容，装配参数以工程为准。
3. VOUT 需要外接 C1（220 nF），LED 回路为 VOUT → R1 → LED1 → GND。
4. 焊接 NT3H2111 时注意 XQFN-8 底部中央金属区标注为 `not for soldering`，
   不要焊接或接电源/地。

## 预置 NFC 数据

使用本仓库的 ESP8266 固件，通过 I²C 写入：

```text
URL: https://ctf.redrock.team
CC:  E1 10 6D 00
```

详细接线、写入流程和协议说明见 [../docs/firmware.md](../docs/firmware.md)。

## 许可

硬件设计文件同样采用 [CC BY-NC-SA 4.0](../LICENSE)，仅限非商业使用；
商业使用需获得作者授权。
