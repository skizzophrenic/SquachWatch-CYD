// SquachWatch-CYD -- the M5Stack Core2's power chip, and the panel reset,
// backlight and speaker enable that hang off it. See m5core2_board.h for the
// board and why begin() probes before it drives.
//
// The AXP192 register recipe is m5stack/M5Core2's own AXP192.cpp, values
// verbatim; the AXP2101 one is their AXP2101.cpp through XPowersLib, the
// same library the T-Watch and the Waveshare C5 3.5" already use here.
#if defined(M5CORE2)
#include "m5core2_board.h"
#include <Arduino.h>
#include <Wire.h>
#include <XPowersLib.h>

namespace M5Core2 {

static const int     PIN_SDA = 21, PIN_SCL = 22;
static const uint8_t AXP     = 0x34;

// ---- the I2C helpers (the same shapes meowkit_board.cpp uses) ---------------

static bool wr(uint8_t dev, uint8_t reg, uint8_t v) {
    Wire.beginTransmission(dev);
    Wire.write(reg); Wire.write(v);
    return Wire.endTransmission() == 0;
}
static bool rd(uint8_t dev, uint8_t reg, uint8_t& v) {
    Wire.beginTransmission(dev);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom(dev, (uint8_t)1) != 1) return false;
    v = (uint8_t)Wire.read();
    return true;
}
static bool rd2(uint8_t dev, uint8_t reg, uint8_t& hi, uint8_t& lo) {
    Wire.beginTransmission(dev);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom(dev, (uint8_t)2) != 2) return false;
    hi = (uint8_t)Wire.read(); lo = (uint8_t)Wire.read();
    return true;
}

// ---- which power chip answered ----------------------------------------------

// Register 0x03 is the IC type on both chips: 0x03 on an AXP192, 0x4A on an
// AXP2101 (XPowersLib's own AXP192/AXP2101Constants.h, and the probe M5Stack's
// AXP.cpp makes). The two revisions wire the same rails to different outputs:
//   rail            AXP192 (v1.0/v1.3)      AXP2101 (v1.1)
//   ESP32 + 3.3 V   DCDC1                   DCDC1 + DCDC3
//   panel/touch RST GPIO4 (reg 0x95/0x96)   ALDO2
//   panel + SD 3.3V LDO2                    ALDO4
//   backlight       DCDC3 (reg 0x27)        BLDO1
//   speaker amp     GPIO2 (reg 0x93/0x94)   ALDO3
static bool          s_2101 = false, s_pmuOk = false;
static XPowersAXP2101 s_2101pmu;

bool isV11() { return s_2101; }

// ---- the AXP192 (v1.0 / v1.3) ----------------------------------------------

static void axp192LcdReset(bool high) {
    uint8_t v = 0;
    if (!rd(AXP, 0x96, v)) return;
    v = high ? (uint8_t)(v | 0x02) : (uint8_t)(v & ~0x02);
    wr(AXP, 0x96, v);
}

static void axp192Spk(bool on) {
    uint8_t v = 0;
    if (!rd(AXP, 0x94, v)) return;
    v = on ? (uint8_t)(v | 0x04) : (uint8_t)(v & ~0x04);
    wr(AXP, 0x94, v);
}

static void axp192Led(bool on) {
    // The charging LED is active low: the bit CLEARED lights it (M5Stack's
    // SetLed).
    uint8_t v = 0;
    if (!rd(AXP, 0x94, v)) return;
    v = on ? (uint8_t)(v & ~0x02) : (uint8_t)(v | 0x02);
    wr(AXP, 0x94, v);
}

// M5Stack's SetBusPowerMode: 0 boosts the M-Bus 5 V from the cell, true lets
// an external 5 V through and leaves the boost off. They boost whenever the
// board is off USB -- their factory firmware does, and so does M5Unified, so
// this copies them rather than second-guessing the PMIC's state machine.
static void axp192BusPower(bool external) {
    uint8_t v = 0;
    if (external) {
        rd(AXP, 0x10, v); wr(AXP, 0x10, (uint8_t)(v & ~0x04));   // EXTEN: boost off
        rd(AXP, 0x90, v); wr(AXP, 0x90, (uint8_t)((v & 0xF8) | 0x07));   // GPIO0 float
    } else {
        rd(AXP, 0x91, v); wr(AXP, 0x91, (uint8_t)((v & 0x0F) | 0xF0));   // GPIO0: LDO out
        rd(AXP, 0x90, v); wr(AXP, 0x90, (uint8_t)((v & 0xF8) | 0x02));   // ... at 3.3 V
        rd(AXP, 0x10, v); wr(AXP, 0x10, (uint8_t)(v | 0x04));   // EXTEN: boost on
    }
}

static bool axp192Begin() {
    uint8_t r = 0;
    bool ok = rd(AXP, 0x12, r);
    if (!ok) return false;

    // VBUS current limit off, as M5Stack leave it.
    ok = rd(AXP, 0x30, r) && ok;
    wr(AXP, 0x30, (uint8_t)((r & 0x04) | 0x02));
    // GPIO1 and GPIO2 as open-drain outputs: GPIO1 the charging LED,
    // GPIO2 the speaker amplifier.
    rd(AXP, 0x92, r); wr(AXP, 0x92, (uint8_t)(r & 0xF8));
    rd(AXP, 0x93, r); wr(AXP, 0x93, (uint8_t)(r & 0xF8));
    // The RTC's backup cell charges from the main one.
    rd(AXP, 0x35, r); wr(AXP, 0x35, (uint8_t)((r & 0x1C) | 0xA2));

    // Voltages first, then the enables, so no rail comes up at whatever its
    // register held. DCDC1 3.35 V (the ESP32), DCDC3 2.8 V (the backlight,
    // 25 mV steps from 700), LDO2 3.3 V (panel logic, touch and the card,
    // 100 mV steps from 1800), LDO3 2.0 V (the motor -- M5Stack set it, and
    // nothing here uses it).
    rd(AXP, 0x26, r); wr(AXP, 0x26, (uint8_t)((r & 0x80) | (uint8_t)((3350 - 700) / 25)));
    rd(AXP, 0x27, r); wr(AXP, 0x27, (uint8_t)((r & 0x80) | (uint8_t)((2800 - 700) / 25)));
    const uint8_t ldo23 = (3300 - 1800) / 100, ldo3 = (2000 - 1800) / 100;
    wr(AXP, 0x28, (uint8_t)((ldo23 << 4) | ldo3));
    // Enables: DCDC1 (bit 0), DCDC3 (bit 1), LDO2 (bit 2). NOT LDO3 (bit 3) --
    // that rail is the vibration motor, and turning it on here buzzed the board
    // from the first boot (felt on hardware, 2026-12-28). The bit is CLEARED
    // rather than merely left alone because the AXP192 is battery-backed: its
    // registers survive an ESP32 reset and a reflash, so a rail an older build
    // switched on stays on through any number of new boots unless a new build
    // turns it off -- exactly what the first try here missed, and the motor
    // kept buzzing after the firmware that enabled it was long gone.
    ok = rd(AXP, 0x12, r) && wr(AXP, 0x12, (uint8_t)((r | 0x07) & ~0x08)) && ok;   // DCDC1, DCDC3, LDO2 on; the motor OFF, whatever went before

    // Charge current 100 mA, and every ADC on for the battery readout.
    rd(AXP, 0x33, r); wr(AXP, 0x33, (uint8_t)((r & 0xF0) | 0x00));
    wr(AXP, 0x82, 0xFF);

    // GPIO4 is the panel/touch reset: configure it, then M5Stack's own pulse.
    rd(AXP, 0x95, r); wr(AXP, 0x95, (uint8_t)((r & 0x72) | 0x84));
    wr(AXP, 0x36, 0x4C);   // DCDC switching frequency, M5Stack's value
    axp192LcdReset(false);
    delay(100);
    axp192LcdReset(true);
    delay(100);   // the panel and the FT6336 both want this before their first byte

    // The M-Bus: fed from USB where there is one, boosted from the cell
    // where there is not (their begin()'s own conditional).
    if (rd(AXP, 0x00, r) && (r & 0x08)) {
        rd(AXP, 0x30, r); wr(AXP, 0x30, (uint8_t)(r | 0x80));
        axp192BusPower(true);
    } else {
        axp192BusPower(false);
    }

    axp192Spk(false);   // a silent board, not a hissing one
    axp192Led(true);    // and the charging LED behaving like a Core2's
    return ok;
}

// ---- the AXP2101 (v1.1) ------------------------------------------------------

static bool axp2101Begin() {
    // XPowersLib's begin() re-checks the IC type itself, so a passing call
    // here means an AXP2101 really did answer at 0x34.
    if (!s_2101pmu.begin(Wire, AXP2101_SLAVE_ADDRESS, PIN_SDA, PIN_SCL)) return false;
    // Rails, in the order M5Stack's own AXP2101.cpp brings them up: the
    // 3.3 V pair, the panel/touch reset line (high = out of reset), the
    // panel-and-card rail, then the backlight at its boot voltage. The amp
    // rail gets its voltage but stays off until amp(true).
    s_2101pmu.setDC1Voltage(3300);     s_2101pmu.enableDC1();
    s_2101pmu.setDC3Voltage(3300);     s_2101pmu.enableDC3();
    s_2101pmu.setALDO2Voltage(3300);  s_2101pmu.enableALDO2();   // LCD/touch reset, high
    s_2101pmu.setALDO4Voltage(3300);  s_2101pmu.enableALDO4();   // panel logic, touch, card
    s_2101pmu.setALDO3Voltage(3300);  s_2101pmu.disableALDO3();  // the amp, off
    s_2101pmu.setBLDO1Voltage(3000);  s_2101pmu.enableBLDO1();   // the backlight
    s_2101pmu.enableBattVoltageMeasure();
    s_2101pmu.enableVbusVoltageMeasure();
    delay(100);   // the rails settle, and the panel has been out of reset
    return true;
}

// ---- the API ----------------------------------------------------------------

bool begin() {
    Wire.begin(PIN_SDA, PIN_SCL, 400000U);   // M5Stack run the Core2's bus at 400 kHz
    delay(10);
    uint8_t ic = 0;
    const bool answered = rd(AXP, 0x03, ic);
    s_2101 = answered && ic == 0x4A;
    if (s_2101) {
        s_pmuOk = axp2101Begin();
        Serial.printf("[core2] AXP2101 (v1.1) %s: rails on, backlight at BLDO1\n",
                      s_pmuOk ? "answered" : "DID NOT ANSWER");
    } else if (answered && ic == 0x03) {
        s_pmuOk = axp192Begin();
        Serial.printf("[core2] AXP192 (v1.0/v1.3) %s: rails on, backlight on DCDC3\n",
                      s_pmuOk ? "answered" : "DID NOT ANSWER");
    } else {
        Serial.printf("[core2] power chip at 0x34 %s (IC type 0x%02X): no rails, expect no picture\n",
                      answered ? "answered with an unknown ID" : "DID NOT ANSWER", ic);
    }
    return s_pmuOk;
}

void setBacklight(uint8_t duty) {
    if (!s_pmuOk) return;
    if (s_2101) {
        // BLDO1, M5Stack's own ScreenBreath() range: 0 is off, and 2400..3300 mV
        // does the dimming (100 mV steps -- coarser than the AXP192's, the
        // v1.1's panel is the one trade of that revision).
        if (duty == 0) { s_2101pmu.disableBLDO1(); return; }
        s_2101pmu.setBLDO1Voltage((uint16_t)(2400 + (uint32_t)duty * 900 / 255));
        s_2101pmu.enableBLDO1();
    } else {
        // DCDC3, the AXP192's backlight rail: off, or 2500..3300 mV -- the
        // range SetLcdVoltage itself enforces, and ScreenBreath() walks.
        uint8_t r = 0;
        if (duty == 0) {
            if (rd(AXP, 0x12, r)) wr(AXP, 0x12, (uint8_t)(r & ~0x02));
            return;
        }
        if (rd(AXP, 0x12, r)) wr(AXP, 0x12, (uint8_t)(r | 0x02));
        rd(AXP, 0x27, r);
        wr(AXP, 0x27, (uint8_t)((r & 0x80) | (uint8_t)((2500 + (uint32_t)duty * 800 / 255 - 700) / 25)));
    }
}

void amp(bool on) {
    if (!s_pmuOk) return;
    if (s_2101) {
        if (on) s_2101pmu.enableALDO3();
        else    s_2101pmu.disableALDO3();
    } else {
        axp192Spk(on);
    }
}

void motor(bool on) {
    if (!s_pmuOk) return;
    if (s_2101) {
        // The v1.1's motor is DLDO1 (M5Stack's own set_vib_motor_voltage rail).
        if (on) { s_2101pmu.setDLDO1Voltage(2000); s_2101pmu.enableDLDO1(); }
        else      s_2101pmu.disableDLDO1();
    } else {
        // The AXP192's LDO3, M5Stack's own SetLDOEnable(3, ...).
        uint8_t r = 0;
        if (rd(AXP, 0x12, r)) wr(AXP, 0x12, on ? (uint8_t)(r | 0x08) : (uint8_t)(r & ~0x08));
    }
}

// ---- the battery -------------------------------------------------------------

// Resting LiPo, per cell: rough, but a percent that moves the right way
// (the same table meowkit_board.cpp uses).
static uint8_t pctFromMv(uint16_t mv) {
    static const uint16_t MV[]  = { 3300, 3500, 3600, 3700, 3750, 3800, 3850, 3900, 4000, 4100, 4200 };
    static const uint8_t  PCT[] = {    0,    5,   10,   20,   30,   40,   50,   60,   75,   90,  100 };
    if (mv <= MV[0]) return 0;
    for (uint8_t i = 1; i < sizeof MV / sizeof MV[0]; i++)
        if (mv <= MV[i]) return (uint8_t)(PCT[i-1] + (uint32_t)(PCT[i] - PCT[i-1]) * (mv - MV[i-1]) / (MV[i] - MV[i-1]));
    return 100;
}

// Read every two seconds at most; the I2C bus is the touch panel's too.
static bool     s_battHas = false, s_battChg = false, s_vbus = false;
static uint16_t s_battMv = 0;
static uint8_t  s_battPct = 0;
static uint32_t s_battAt = 0;
static void battSample() {
    const uint32_t now = millis();
    if (s_battAt && now - s_battAt < 2000) return;
    s_battAt = now ? now : 1;
    if (!s_pmuOk) { s_battHas = false; return; }
    if (s_2101) {
        s_vbus    = s_2101pmu.isVbusIn();
        s_battHas = s_2101pmu.isBatteryConnect();
        s_battChg = s_2101pmu.isCharging();
        s_battMv  = (uint16_t)(s_2101pmu.getBattVoltage() / 1000);
        s_battPct = s_battHas ? (uint8_t)s_2101pmu.getBatteryPercent() : 0;
        if (s_battHas && s_battPct == 0 && s_battMv > 3000)
            s_battPct = pctFromMv(s_battMv);   // the chip's own table refused; ours won't
        return;
    }
    uint8_t st = 0, ch = 0, hi = 0, lo = 0;
    if (!rd(AXP, 0x00, st) || !rd(AXP, 0x01, ch)) return;
    s_vbus    = (st & 0x20) != 0;   // VBUS present
    s_battHas = (ch & 0x20) != 0;   // a cell on the connector
    s_battChg = (st & 0x04) != 0;   // charging now
    // 12 bits, 1.1 mV a step: the high byte, then the low nibble.
    if (rd2(AXP, 0x78, hi, lo)) {
        s_battMv = (uint16_t)((((uint32_t)hi << 4) | (lo & 0x0F)) * 11 / 10);
        s_battPct = pctFromMv(s_battMv);
    }
    // Read 0 V just after boot: the ADC was only switched on in begin() and
    // has not sampled yet. Not a reading; ask again on the next call.
    if (s_battHas && s_battMv == 0) s_battAt = 0;
}

bool battery(uint8_t& pct, bool& charging) {
    battSample();
    if (!s_battHas) return false;
    pct = s_battPct;
    charging = s_battChg;
    return true;
}

void batteryLine(char* out, size_t n) {
    battSample();
    if (!s_battHas) { snprintf(out, n, "%s", s_vbus ? "USB" : "NONE"); return; }
    snprintf(out, n, "%u%% %u.%02uV%s", (unsigned)s_battPct,
             (unsigned)(s_battMv / 1000), (unsigned)(s_battMv % 1000 / 10), s_battChg ? "+" : "");
}

void scanBus() {
    char line[160];
    int n = snprintf(line, sizeof line, "[core2] I2C:");
    for (uint8_t a = 0x08; a < 0x78; a++) {
        Wire.beginTransmission(a);
        if (Wire.endTransmission() == 0 && n < (int)sizeof line - 6) n += snprintf(line + n, sizeof line - n, " %02X", a);
    }
    Serial.println(line);
}

}  // namespace M5Core2
#endif  // M5CORE2
