#include "nt3h2111.h"

#include <string.h>

namespace {

// 数据手册 Rev. 3.6, Table 8：1k 版本使用整个 Sector 0 用户区时的 CC。
const uint8_t kNdefCc[4] = {0xE1, 0x10, 0x6D, 0x00};

const uint8_t kSessionBlock = 0xFE;
const uint8_t kNsReg = 0x06;
const uint8_t kNregI2cLockedMask = 0x40;

// EEPROM 典型写周期为 4 ms；NXP TN00042 要求至少等待 4.5 ms。
const unsigned long kEepromWriteMs = 5;

struct UriPrefix {
  const char* text;
  uint8_t code;
};

// 顺序很重要：长前缀必须放在短前缀之前。
const UriPrefix kUriWritePrefixes[] = {
    {"https://www.", 0x02},
    {"http://www.", 0x01},
    {"https://", 0x04},
    {"http://", 0x03},
    {"mailto:", 0x06},
    {"tel:", 0x05},
};

struct UriPrefixText {
  uint8_t code;
  const char* text;
};

const UriPrefixText kUriReadPrefixes[] = {
    {0x00, ""},
    {0x01, "http://www."},
    {0x02, "https://www."},
    {0x03, "http://"},
    {0x04, "https://"},
    {0x05, "tel:"},
    {0x06, "mailto:"},
};

uint8_t findUriPrefix(const char* uri, const char*& suffix) {
  for (const UriPrefix& prefix : kUriWritePrefixes) {
    const size_t length = strlen(prefix.text);
    if (strncmp(uri, prefix.text, length) == 0) {
      suffix = uri + length;
      return prefix.code;
    }
  }
  suffix = uri;
  return 0x00;
}

const char* uriPrefixText(uint8_t code) {
  for (const UriPrefixText& prefix : kUriReadPrefixes) {
    if (prefix.code == code) {
      return prefix.text;
    }
  }
  return nullptr;
}

// 从 TLV 序列中取出第一条 NDEF TLV 的有效载荷。
bool findNdefTlv(const uint8_t* data, size_t size, const uint8_t*& message,
                 size_t& messageLength) {
  size_t pos = 0;
  while (pos < size) {
    const uint8_t type = data[pos++];

    if (type == 0x00) {  // NULL TLV
      continue;
    }
    if (type == 0xFE) {  // Terminator TLV
      return false;
    }
    if (pos >= size) {
      return false;
    }

    uint32_t length = data[pos++];
    if (length == 0xFF) {  // 3 字节长度格式
      if (pos + 2 > size) {
        return false;
      }
      length = (static_cast<uint32_t>(data[pos]) << 8) | data[pos + 1];
      pos += 2;
    }
    if (length > size - pos) {
      return false;
    }

    if (type == 0x03) {  // NDEF Message TLV
      message = data + pos;
      messageLength = static_cast<size_t>(length);
      return true;
    }
    pos += length;
  }
  return false;
}

bool parseUriRecord(const uint8_t* message, size_t messageLength, char* out,
                    size_t outSize) {
  if (out == nullptr || outSize == 0) {
    return false;
  }
  if (messageLength == 0) {
    out[0] = '\0';
    return true;
  }
  if (messageLength < 3) {
    return false;
  }

  const uint8_t header = message[0];
  const bool shortRecord = (header & 0x10) != 0;
  const bool hasIdLength = (header & 0x08) != 0;
  const uint8_t tnf = header & 0x07;

  // 只解析 well-known 类型的单个短 URI 记录。
  if ((header & 0x20) != 0 || (header & 0x80) == 0 || tnf != 0x01) {
    return false;
  }

  const uint8_t typeLength = message[1];
  size_t pos = 2;
  uint32_t payloadLength = 0;
  if (shortRecord) {
    if (pos >= messageLength) {
      return false;
    }
    payloadLength = message[pos++];
  } else {
    if (pos + 4 > messageLength) {
      return false;
    }
    payloadLength = (static_cast<uint32_t>(message[pos]) << 24) |
                    (static_cast<uint32_t>(message[pos + 1]) << 16) |
                    (static_cast<uint32_t>(message[pos + 2]) << 8) |
                    message[pos + 3];
    pos += 4;
  }

  uint8_t idLength = 0;
  if (hasIdLength) {
    if (pos >= messageLength) {
      return false;
    }
    idLength = message[pos++];
  }

  if (pos + typeLength > messageLength) {
    return false;
  }
  const uint8_t* type = message + pos;
  pos += typeLength;

  if (pos + idLength > messageLength) {
    return false;
  }
  pos += idLength;

  if (payloadLength > messageLength - pos) {
    return false;
  }
  if (typeLength != 1 || type[0] != 'U' || payloadLength < 1) {
    return false;
  }

  const uint8_t prefixCode = message[pos++];
  --payloadLength;
  const char* prefix = uriPrefixText(prefixCode);
  if (prefix == nullptr) {
    return false;
  }

  const size_t prefixLength = strlen(prefix);
  if (prefixLength + payloadLength + 1 > outSize) {
    return false;
  }
  memcpy(out, prefix, prefixLength);
  memcpy(out + prefixLength, message + pos, payloadLength);
  out[prefixLength + payloadLength] = '\0';
  return true;
}

}  // namespace

NT3H2111::NT3H2111(TwoWire& wire, uint8_t address)
    : wire_(wire), address_(address) {}

bool NT3H2111::validBlock(uint8_t block) const {
  return (block <= kLastEepromBlock) ||
         (block >= kSramFirstBlock && block <= kSramLastBlock);
}

bool NT3H2111::begin() { return isConnected(); }

bool NT3H2111::isConnected() {
  uint8_t block[kBlockSize];
  return readBlock(kConfigBlock, block);
}

bool NT3H2111::readBlock(uint8_t block, uint8_t out[kBlockSize]) {
  if (!validBlock(block) || out == nullptr) {
    return false;
  }

  // 清掉上一次失败读取可能残留的字节。
  while (wire_.available() > 0) {
    wire_.read();
  }

  // 数据手册 Figure 18：MEMA 之后必须 STOP，然后再 START 读取。
  wire_.beginTransmission(address_);
  wire_.write(block);
  if (wire_.endTransmission(true) != 0) {
    return false;
  }

  // 若用户把 I2C_CLOCK_STR 配置成 0b，MEMA 的 STOP 与读的 START
  // 之间至少要间隔 50 us；默认配置下多等这 50 us 也无害。
  delayMicroseconds(50);

  const size_t received =
      wire_.requestFrom(address_, static_cast<size_t>(kBlockSize), true);
  if (received != kBlockSize) {
    while (wire_.available() > 0) {
      wire_.read();
    }
    return false;
  }

  for (uint8_t i = 0; i < kBlockSize; ++i) {
    out[i] = static_cast<uint8_t>(wire_.read());
  }
  return true;
}

bool NT3H2111::writeBlock(uint8_t block, const uint8_t in[kBlockSize]) {
  if (!validBlock(block) || in == nullptr) {
    return false;
  }

  // 一条 Block WRITE 必须正好是 MEMA + 16 个数据字节。
  wire_.beginTransmission(address_);
  wire_.write(block);
  wire_.write(in, kBlockSize);
  if (wire_.endTransmission(true) != 0) {
    return false;
  }

  // STOP 触发 EEPROM 编程，期间不能再发任何命令。
  delay(kEepromWriteMs);
  return true;
}

bool NT3H2111::writeSessionRegister(uint8_t rega, uint8_t mask,
                                    uint8_t value) {
  wire_.beginTransmission(address_);
  wire_.write(kSessionBlock);
  wire_.write(rega);
  wire_.write(mask);
  wire_.write(value);
  return wire_.endTransmission(true) == 0;
}

bool NT3H2111::isNdefFormatted() {
  uint8_t block[kBlockSize];
  if (!readBlock(kConfigBlock, block)) {
    return false;
  }
  return memcmp(block + 12, kNdefCc, sizeof(kNdefCc)) == 0;
}

bool NT3H2111::formatNdef() {
  uint8_t block[kBlockSize];
  if (!readBlock(kConfigBlock, block)) {
    return false;
  }
  if (memcmp(block + 12, kNdefCc, sizeof(kNdefCc)) == 0) {
    return true;
  }

  // 块 0 的 byte 0 读出来固定是 04h(UID0)，不能原样写回，否则芯片
  // 的 I2C 地址会变成 02h。这里必须显式写入当前 7 位地址左移一位。
  block[0] = static_cast<uint8_t>((address_ << 1) & 0xFE);
  memcpy(block + 12, kNdefCc, sizeof(kNdefCc));
  if (!writeBlock(kConfigBlock, block)) {
    return false;
  }

  uint8_t verify[kBlockSize];
  if (!readBlock(kConfigBlock, verify)) {
    return false;
  }
  return memcmp(verify + 12, kNdefCc, sizeof(kNdefCc)) == 0;
}

bool NT3H2111::writeUri(const char* uri) {
  if (uri == nullptr || !formatNdef()) {
    return false;
  }

  const char* suffix = nullptr;
  const uint8_t prefixCode = findUriPrefix(uri, suffix);
  const size_t suffixLength = strlen(suffix);
  if (suffixLength == 0 || suffixLength > kMaxUriSuffix) {
    return false;
  }

  // TLV: 03 <len> | NDEF: D1 01 <payload_len> 55 <prefix> <uri> | FE
  const size_t messageLength = 5 + suffixLength;
  const size_t tlvLength = 2 + messageLength + 1;
  uint8_t tlv[2 + 254 + 1] = {0};

  tlv[0] = 0x03;
  tlv[1] = static_cast<uint8_t>(messageLength);
  tlv[2] = 0xD1;  // MB=1, ME=1, SR=1, TNF=well-known
  tlv[3] = 0x01;  // type length
  tlv[4] = static_cast<uint8_t>(1 + suffixLength);
  tlv[5] = 'U';
  tlv[6] = prefixCode;
  memcpy(tlv + 7, suffix, suffixLength);
  tlv[7 + suffixLength] = 0xFE;  // NDEF TLV terminator

  // 只重写新消息占用的块；终止符之后的旧数据会被 NFC 读取器忽略。
  size_t offset = 0;
  uint8_t blockNumber = kUserFirstBlock;
  while (offset < tlvLength) {
    uint8_t block[kBlockSize] = {0};
    size_t chunk = tlvLength - offset;
    if (chunk > kBlockSize) {
      chunk = kBlockSize;
    }
    memcpy(block, tlv + offset, chunk);
    if (!writeBlock(blockNumber, block)) {
      return false;
    }
    ++blockNumber;
    offset += chunk;
  }
  return true;
}

bool NT3H2111::readUri(char* out, size_t outSize) {
  if (out == nullptr || outSize == 0) {
    return false;
  }

  // 最大 TLV 为 257 字节（17 块），足以覆盖本驱动可写入的最长 URI。
  uint8_t data[17 * kBlockSize];
  for (uint8_t i = 0; i < 17; ++i) {
    if (!readBlock(static_cast<uint8_t>(kUserFirstBlock + i),
                   data + static_cast<size_t>(i) * kBlockSize)) {
      return false;
    }
  }

  const uint8_t* message = nullptr;
  size_t messageLength = 0;
  if (!findNdefTlv(data, sizeof(data), message, messageLength)) {
    return false;
  }
  return parseUriRecord(message, messageLength, out, outSize);
}

bool NT3H2111::clearNdef() {
  uint8_t block[kBlockSize] = {0};
  block[0] = 0x03;
  block[1] = 0x00;
  block[2] = 0xFE;
  return writeBlock(kUserFirstBlock, block);
}

bool NT3H2111::releaseI2cLock() {
  // NS_REG (FEh / REGA 06h) 的 bit 6 是 I2C_LOCKED，mask 置 1 才修改。
  return writeSessionRegister(kNsReg, kNregI2cLockedMask, 0x00);
}
