// SquachWatch-CYD -- the CST9217's touch, over I2C. See cst9217_touch.h.
#include "cst9217_touch.h"
#if defined(WS_S3_AMOLED175)
#include <Arduino.h>
#include <Wire.h>
#include "ws_s3_amoled175_board.h"

namespace Cst9217 {

static const uint16_t REG_DATA       = 0xD000;
static const uint16_t REG_CMD_MODE   = 0xD101;
static const uint16_t REG_PROJECT_ID = 0xD204;
static const uint16_t CHIP_ID        = 0x9217;
static const size_t   REPORT_LEN     = 10;      // one point and its header

static bool s_up = false;

static bool readRegs(uint16_t reg, uint8_t* out, size_t n) {
    Wire.beginTransmission(ADDR);
    Wire.write((uint8_t)(reg >> 8));
    Wire.write((uint8_t)reg);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom((uint16_t)ADDR, (size_t)n) != n) return false;
    for (size_t i = 0; i < n; i++) out[i] = (uint8_t)Wire.read();
    return true;
}

static bool writeRegs(uint16_t reg, const uint8_t* data, size_t n) {
    Wire.beginTransmission(ADDR);
    Wire.write((uint8_t)(reg >> 8));
    Wire.write((uint8_t)reg);
    for (size_t i = 0; i < n; i++) Wire.write(data[i]);
    return Wire.endTransmission() == 0;
}

void begin(int sda, int scl, int rst, int irq) {
    Wire.begin(sda, scl, 400000);
    pinMode(irq, INPUT);
    pinMode(rst, OUTPUT);
    digitalWrite(rst, LOW);
    delay(10);
    digitalWrite(rst, HIGH);
    delay(50);
    const uint8_t cmd[2] = { 0xD1, 0x01 };
    writeRegs(REG_CMD_MODE, cmd, sizeof cmd);
    delay(10);
    uint8_t id[4] = { 0, 0, 0, 0 };
    readRegs(REG_PROJECT_ID, id, sizeof id);
    const uint16_t chip = (uint16_t)((id[3] << 8) | id[2]);
    s_up = (chip == CHIP_ID);
    if (s_up) Serial.printf("[touch] CST9217 answered (id 0x%04X)\n", (unsigned)chip);
    else      Serial.printf("[touch] CST9217 not found (got 0x%04X)\n", (unsigned)chip);
}

bool probe() { return s_up; }

bool read(uint16_t& x, uint16_t& y) {
    if (!s_up) return false;
    // A refused read is not retried for a while: the Wire library logs every
    // one, and a busy chip stays busy for milliseconds, not microseconds.
    static uint32_t s_nextTry = 0;
    const uint32_t now = millis();
    if ((int32_t)(now - s_nextTry) < 0) return false;
    uint8_t raw[REPORT_LEN] = { 0 };
    if (!readRegs(REG_DATA, raw, sizeof raw)) { s_nextTry = now + 50; return false; }
    int px, py, lx, ly;
    if (!parse(raw, WsAmoled::PANEL, px, py)) return false;
    if (!WsAmoled::physToLogical(px, py, lx, ly)) return false;   // the black ring
    x = (uint16_t)lx;
    y = (uint16_t)ly;
    return true;
}

}  // namespace Cst9217
#endif  // WS_S3_AMOLED175
