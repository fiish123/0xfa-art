#pragma once

#include <Arduino.h>
#include <Wire.h>

// NT3H2111 (NTAG I2C plus, 1 kB) 的最小 I2C 驱动。
//
// 只实现 I2C 侧的 16 字节块读写，以及“可擦写 NDEF URI”所需的
// EEPROM 格式化、写入、读取和清空。NFC 射频侧无需任何命令。
class NT3H2111 {
 public:
  static constexpr uint8_t kDefaultAddress = 0x55;  // 7 位 I2C 地址
  static constexpr uint8_t kBlockSize = 16;
  static constexpr uint8_t kConfigBlock = 0x00;      // 含 I2C 地址、UID、CC
  static constexpr uint8_t kUserFirstBlock = 0x01;   // 用户区第一块（NFC page 4）
  static constexpr uint8_t kLastEepromBlock = 0x3A;
  static constexpr uint8_t kSramFirstBlock = 0xF8;
  static constexpr uint8_t kSramLastBlock = 0xFB;

  // NDEF URI 记录中，去掉 URI 前缀后的最大长度（对应单字节 TLV 长度）。
  static constexpr size_t kMaxUriSuffix = 249;

  explicit NT3H2111(TwoWire& wire = Wire,
                    uint8_t address = kDefaultAddress);

  // 检测芯片。成功后如需立即让手机读取，请调用 releaseI2cLock()。
  bool begin();
  bool isConnected();

  // 读/写一个 16 字节块。EEPROM 写操作会自动等待 5 ms 编程时间。
  // block 可为 EEPROM 0x00..0x3A 或 SRAM 0xF8..0xFB。
  // 注意：直接写块 0 会同时改写 I2C 地址和锁位，通常应使用 formatNdef()。
  bool readBlock(uint8_t block, uint8_t out[kBlockSize]);
  bool writeBlock(uint8_t block, const uint8_t in[kBlockSize]);

  // 检查/设置 Capability Container (CC) 为 E1 10 6D 00。
  // 写块 0 时会保留 UID、SAK、ATQA、静态锁位，并显式写回原 I2C 地址。
  bool isNdefFormatted();
  bool formatNdef();

  // 写入单条 URI NDEF 记录（自动格式化 CC）。支持 http/https/tel/mailto。
  // 例如 "https://ctf.redrock.team"。单条记录最大 257 字节 TLV，位于块 1 起。
  bool writeUri(const char* uri);

  // 读取块 1 起的第一条 NDEF URI 记录，输出完整 URI（含前缀）。
  // outSize 至少为 URI 长度 + 1；空 NDEF 时返回 true 且 out 为空串。
  bool readUri(char* out, size_t outSize);

  // 写入空的 NDEF TLV：03 00 FE，手机将看到一张空卡。
  bool clearNdef();

  // 清除 NS_REG 的 I2C_LOCKED 位，释放总线仲裁，让 NFC 侧可立即访问。
  bool releaseI2cLock();

 private:
  TwoWire& wire_;
  uint8_t address_;

  bool validBlock(uint8_t block) const;
  bool writeSessionRegister(uint8_t rega, uint8_t mask, uint8_t value);
};
