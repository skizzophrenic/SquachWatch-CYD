#if defined(WS_S3_35)
#include <Arduino.h>
#include <Wire.h>
#define XPOWERS_CHIP_AXP2101
#include <XPowersLib.h>
#include "clock.h"
#include "ws_s3_35.h"

// ---- Waveshare ESP32-S3-Touch-LCD-3.5: power, expander, clock chip --------
// Everything here lives on ONE I2C bus (SDA 8 / SCL 7): the AXP2101 power
// chip (0x34), the TCA9554 expander (0x20), the FT6336 touch (0x38), the
// ES8311 codec (0x18), the PCF85063 RTC (0x51) and the QMI8658 IMU (0x6B).
// Pins and sequence from Waveshare's own examples and BSP
// (github.com/waveshareteam/ESP32-S3-Touch-LCD-3.5).
static XPowersAXP2101 s_wsPmu;
static bool           s_wsPmuOk = false;
static const uint8_t  WS_TCA = 0x20;

static bool wsTcaWrite(uint8_t reg, uint8_t v) {
    Wire.beginTransmission(WS_TCA); Wire.write(reg); Wire.write(v);
    return Wire.endTransmission() == 0;
}
// Runs first thing in setup(), before tft.init(): the panel's reset line is
// the expander's EXIO1, and nothing on the bus answers until the PMU's rails
// are up. EXIO1 = LCD + touch reset, EXIO7 = speaker amp enable (held high,
// as Waveshare's firmware does), EXIO6 = PWR button, EXIO3 = card detect.
static void powerUpImpl() {
    Wire.begin(8, 7, 400000);
    s_wsPmuOk = s_wsPmu.begin(Wire, AXP2101_SLAVE_ADDRESS, 8, 7);
    if (!s_wsPmuOk) {
        Serial.println("[pmu] AXP2101 did not answer");
    } else {
        // The rails Waveshare's BSP sets. The PMU watchdog their firmware
        // arms is switched OFF: nothing here feeds it.
        s_wsPmu.disableWatchdog();
        s_wsPmu.setVbusVoltageLimit(XPOWERS_AXP2101_VBUS_VOL_LIM_4V36);
        s_wsPmu.setVbusCurrentLimit(XPOWERS_AXP2101_VBUS_CUR_LIM_1500MA);
        s_wsPmu.setSysPowerDownVoltage(2600);
        s_wsPmu.setDC1Voltage(3300);
        s_wsPmu.setDC3Voltage(3300);
        s_wsPmu.setDC5Voltage(3300);
        s_wsPmu.setALDO1Voltage(3300); s_wsPmu.setALDO2Voltage(3300);
        s_wsPmu.setALDO3Voltage(3300); s_wsPmu.setALDO4Voltage(3300);
        s_wsPmu.setBLDO1Voltage(1500); s_wsPmu.setBLDO2Voltage(2800);
        s_wsPmu.setDLDO1Voltage(3300);
        s_wsPmu.enableDC3(); s_wsPmu.enableDC5();
        s_wsPmu.enableALDO1(); s_wsPmu.enableALDO2(); s_wsPmu.enableALDO3(); s_wsPmu.enableALDO4();
        s_wsPmu.enableBLDO1(); s_wsPmu.enableBLDO2(); s_wsPmu.enableDLDO1();
        s_wsPmu.settDC1WorkModeToPwm(true);   // Waveshare's fix for low-brightness flicker
        s_wsPmu.disableTSPinMeasure();
        s_wsPmu.enableBattDetection();
        s_wsPmu.enableVbusVoltageMeasure();
        s_wsPmu.enableBattVoltageMeasure();
        s_wsPmu.enableSystemVoltageMeasure();
        s_wsPmu.setChargingLedMode(XPOWERS_CHG_LED_CTRL_CHG);
        s_wsPmu.disableIRQ(XPOWERS_AXP2101_ALL_IRQ);
        s_wsPmu.clearIrqStatus();
        s_wsPmu.setPrechargeCurr(XPOWERS_AXP2101_PRECHARGE_50MA);
        s_wsPmu.setChargerConstantCurr(XPOWERS_AXP2101_CHG_CUR_500MA);
        s_wsPmu.setChargerTerminationCurr(XPOWERS_AXP2101_CHG_ITERM_25MA);
        s_wsPmu.setChargeTargetVoltage(XPOWERS_AXP2101_CHG_VOL_4V2);
        s_wsPmu.enableButtonBatteryCharge();
        s_wsPmu.setButtonBatteryChargeVoltage(3300);
    }
    // Expander: EXIO1 and EXIO7 outputs (config bit 0 = output), the rest in.
    // Reset pulse on EXIO1 with EXIO7 high, the BSP's own order and delays.
    wsTcaWrite(0x01, 0x80);
    wsTcaWrite(0x03, 0x7D);
    delay(100);
    wsTcaWrite(0x01, 0x82);
    delay(100);
    Serial.printf("[pmu] AXP2101 %s: battery %d%%, %s\n", s_wsPmuOk ? "up" : "DOWN",
                  s_wsPmuOk ? (int)s_wsPmu.getBatteryPercent() : -1,
                  s_wsPmuOk && s_wsPmu.isVbusIn() ? "on USB" : "on battery");
}

// The PCF85063's registers are NOT the PCF8563's (the watch's): seconds sit at
// 0x04, with a RAM byte at 0x03 that carries our mark. Kept in UTC.
static const uint8_t WS_RTC = 0x51;
static const uint8_t WS_RTC_MARK = 0x5A;
static bool s_wsRtcLoading = false;
static uint8_t wsBcd(uint8_t v) { return (uint8_t)((v / 10) << 4 | (v % 10)); }
static uint8_t wsUnbcd(uint8_t v) { return (uint8_t)((v >> 4) * 10 + (v & 0x0F)); }
static int32_t wsDays(int y, unsigned m, unsigned d) {
    y -= m <= 2;
    const int era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = (unsigned)(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (int32_t)doe - 719468;
}
static void wsCivil(int32_t z, int& y, unsigned& m, unsigned& d) {
    z += 719468;
    const int era = (z >= 0 ? z : z - 146096) / 146097;
    const unsigned doe = (unsigned)(z - era * 146097);
    const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    y = (int)yoe + era * 400;
    const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const unsigned mp = (5 * doy + 2) / 153;
    d = doy - (153 * mp + 2) / 5 + 1;
    m = mp < 10 ? mp + 3 : mp - 9;
    y += (m <= 2);
}
static void wsRtcWrite(uint32_t epoch) {
    if (s_wsRtcLoading) return;
    int y; unsigned mo, d;
    wsCivil((int32_t)(epoch / 86400u), y, mo, d);
    const uint32_t sod = epoch % 86400u;
    Wire.beginTransmission(WS_RTC);
    Wire.write(0x00); Wire.write(0x00); Wire.write(0x00);          // control 1 (running, 24 h), control 2
    bool ok = Wire.endTransmission() == 0;
    Wire.beginTransmission(WS_RTC);
    Wire.write(0x03); Wire.write(WS_RTC_MARK);                      // our mark in the RAM byte
    ok = (Wire.endTransmission() == 0) && ok;
    Wire.beginTransmission(WS_RTC);
    Wire.write(0x04);
    Wire.write(wsBcd((uint8_t)(sod % 60)));                         // seconds, OS flag cleared
    Wire.write(wsBcd((uint8_t)(sod / 60 % 60)));
    Wire.write(wsBcd((uint8_t)(sod / 3600)));
    Wire.write(wsBcd((uint8_t)d));
    Wire.write((uint8_t)((epoch / 86400u + 4) % 7));                // 1970-01-01 was a Thursday
    Wire.write(wsBcd((uint8_t)mo));
    Wire.write(wsBcd((uint8_t)(y % 100)));
    ok = (Wire.endTransmission() == 0) && ok;
    Serial.printf("[rtc] clock chip %s\n", ok ? "written" : "write FAILED");
}
static uint32_t wsRtcRead(bool* lost = nullptr, bool* foreign = nullptr) {
    if (lost) *lost = false;
    if (foreign) *foreign = false;
    Wire.beginTransmission(WS_RTC);
    Wire.write(0x03);
    if (Wire.endTransmission(false) != 0 || Wire.requestFrom(WS_RTC, (uint8_t)8) != 8) return 0;
    uint8_t r[8];
    for (uint8_t i = 0; i < 8; i++) r[i] = Wire.read();
    if (r[0] != WS_RTC_MARK) { if (foreign) *foreign = true; return 0; }   // factory firmware's time: not ours
    if (r[1] & 0x80) { if (lost) *lost = true; return 0; }                 // oscillator stopped
    const int y = 2000 + wsUnbcd(r[7]);
    const unsigned mo = wsUnbcd(r[6] & 0x1F), d = wsUnbcd(r[4] & 0x3F);
    if (mo < 1 || mo > 12 || d < 1 || d > 31) return 0;
    return (uint32_t)wsDays(y, mo, d) * 86400u + wsUnbcd(r[3] & 0x3F) * 3600u
         + wsUnbcd(r[2] & 0x7F) * 60u + wsUnbcd(r[1] & 0x7F);
}
static void rtcBeginImpl() {
    bool lost = false, foreign = false;
    const uint32_t t = wsRtcRead(&lost, &foreign);
    if (t) {
        s_wsRtcLoading = true;
        const bool ok = Clock::setEpoch(t) && Clock::isSet();
        s_wsRtcLoading = false;
        Serial.printf("[rtc] clock chip says %lu: %s\n", (unsigned long)t, ok ? "clock set from it" : "not believable");
    } else {
        Serial.printf("[rtc] clock chip has no time (%s)\n", lost ? "backup ran out" : foreign ? "not set by SquachWatch" : "not answering");
    }
    Clock::onSet(wsRtcWrite);
    if (!t && Clock::trusted()) wsRtcWrite(Clock::nowEpoch());
}

namespace Ws35 {
void powerUp()  { powerUpImpl(); }
void rtcBegin() { rtcBeginImpl(); }
int  batteryPercent() { if (!s_wsPmuOk) return -1; const int p = s_wsPmu.getBatteryPercent(); return (p >= 0 && p <= 100) ? p : -1; }
bool charging()       { return s_wsPmuOk && s_wsPmu.isCharging(); }
uint16_t batteryMv()  { return (s_wsPmuOk && s_wsPmu.isBatteryConnect()) ? (uint16_t)s_wsPmu.getBattVoltage() : 0; }
}
#endif
