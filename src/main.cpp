#include <Arduino.h>
#include <Wire.h>

#include <string.h>

#include "nt3h2111.h"

// ESP8266 I2C 引脚：D2=GPIO4(SDA)，D1=GPIO5(SCL)。
static constexpr uint8_t kSdaPin = 4;
static constexpr uint8_t kSclPin = 5;

// 手机扫到后会打开这个网页。
static const char kUrl[] = "https://ctf.redrock.team";

static NT3H2111 tag;

void setup() {
  Serial.begin(115200);
  delay(100);
  Serial.println();
  Serial.println(F("NT3H2111 I2C NDEF demo"));

  Wire.begin(kSdaPin, kSclPin);
  Wire.setClock(100000);

  if (!tag.begin()) {
    Serial.println(F("NT3H2111 not found at 0x55; check VCC/SDA/SCL"));
    return;
  }

  char currentUrl[96];
  const bool alreadyProgrammed =
      tag.isNdefFormatted() &&
      tag.readUri(currentUrl, sizeof(currentUrl)) &&
      strcmp(currentUrl, kUrl) == 0;

  if (alreadyProgrammed) {
    Serial.println(F("NDEF already contains the target URL"));
  } else {
    Serial.println(F("Formatting/writing NDEF URL..."));
    if (!tag.writeUri(kUrl)) {
      Serial.println(F("NDEF write failed (keep the phone away while writing)"));
      tag.releaseI2cLock();
      return;
    }
    Serial.println(F("NDEF write done"));
  }

  // 读回验证，同时输出当前内容。
  if (tag.readUri(currentUrl, sizeof(currentUrl))) {
    Serial.print(F("NFC URL: "));
    Serial.println(currentUrl);
  } else {
    Serial.println(F("NDEF read-back failed"));
  }

  // 释放 I2C_LOCKED，否则 NFC 侧默认要等约 20 ms 的看门狗超时。
  tag.releaseI2cLock();
  Serial.println(F("Ready; tap a phone on the antenna"));
}

void loop() {
  // 不轮询 I2C：避免一直占用 I2C_LOCKED，让 NFC 侧随时可读写。
  delay(1000);
}
