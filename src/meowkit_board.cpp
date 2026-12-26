// SquachWatch-CYD -- the MeowKit-S3's power chip, I/O expander and backlight.
// See meowkit_board.h for the board and why the order of begin() matters.
#if defined(MEOWKIT)
#include "serial_drain.h"
#include "meowkit_board.h"
#include <Arduino.h>
#include <Wire.h>
#include <driver/gpio.h>
#include <soc/gpio_sig_map.h>
#include <rom/gpio.h>
#include <nvs.h>
#include <nvs_flash.h>
#include <esp_partition.h>
#include <esp_idf_version.h>
#include "blackbox.h"

namespace MeowKit {

// ---- the first boot over the maker's firmware (see meowkit_board.h) ----------

// Namespaces only SquachWatch writes: any one of them means the store is ours.
static const char* const OUR_NS[] = { "settings", "squachwatch", "squachy", "clock" };
static const char* const MARK_NS = "sqwboard";   // the mark: first boot done

// One NVS iteration step, either side of the IDF 5 signature change (the same
// shapes main.cpp's physicalNvsWipe() uses).
static nvs_iterator_t nvsFind(const char* ns) {
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
    nvs_iterator_t it = nullptr;
    if (nvs_entry_find(NVS_DEFAULT_PART_NAME, ns, NVS_TYPE_ANY, &it) != ESP_OK) return nullptr;
    return it;
#else
    return nvs_entry_find(NVS_DEFAULT_PART_NAME, ns, NVS_TYPE_ANY);
#endif
}
static nvs_iterator_t nvsNext(nvs_iterator_t it) {
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
    if (!it) return nullptr;
    if (nvs_entry_next(&it) == ESP_OK) return it;
    if (it) nvs_release_iterator(it);
    return nullptr;
#else
    return nvs_entry_next(it);
#endif
}
static bool nvsHas(const char* ns) {
    nvs_iterator_t it = nvsFind(ns);
    if (!it) return false;
    nvs_release_iterator(it);
    return true;
}

void firstInstallClean() {
    if (nvsHas(MARK_NS)) return;   // every boot after the first: nothing to do
    bool ours = false;
    for (const char* ns : OUR_NS) if (nvsHas(ns)) { ours = true; break; }
    if (!ours) {
        // Count what is there and name the namespaces, for the console. Names
        // only: the values include the owner's WiFi password.
        unsigned n = 0, shown = 0;
        char seen[6][16] = {};
        for (nvs_iterator_t it = nvsFind(nullptr); it; it = nvsNext(it)) {
            nvs_entry_info_t info;
            nvs_entry_info(it, &info);
            n++;
            bool dup = false;
            for (unsigned i = 0; i < shown; i++) if (strcmp(seen[i], info.namespace_name) == 0) dup = true;
            if (!dup && shown < 6) strlcpy(seen[shown++], info.namespace_name, sizeof seen[0]);
        }
        if (n) {
            Serial.printf("[meowkit] first boot over other firmware: %u saved entries not ours (", n);
            for (unsigned i = 0; i < shown; i++) Serial.printf("%s%s", i ? " " : "", seen[i]);
            Serial.println(") -- erasing them, the black box and the crash summary");
        } else {
            Serial.println("[meowkit] first boot: clearing the black box and crash summary areas");
        }
        nvs_flash_erase();   // de-initialises, then erases every page
        nvs_flash_init();
        // The maker's app bytes under SquachWatch's crash records: both are
        // checked on read, but a clean start costs a second, once.
        if (const esp_partition_t* cd = esp_partition_find_first(ESP_PARTITION_TYPE_DATA,
                                                                 ESP_PARTITION_SUBTYPE_DATA_COREDUMP, nullptr))
            esp_partition_erase_range(cd, 0, cd->size);
        BlackBox::wipe();
    }
    nvs_handle_t h;
    if (nvs_open(MARK_NS, NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_u8(h, "done", 1);
        nvs_commit(h);
        nvs_close(h);
    }
    Serial.println(ours ? "[meowkit] SquachWatch settings found: first-boot mark written, nothing erased"
                        : "[meowkit] first boot done: a clean start");
}

static const uint8_t AXP = 0x34;
static const uint8_t EXP = 0x19;

// PCA9557 registers: 0 input, 1 output, 2 polarity inversion, 3 direction
// (1 = input).
static const uint8_t EXP_OUT = 0x01, EXP_POL = 0x02, EXP_DIR = 0x03;
static const uint8_t IO_LCD_RST = 1u << 0, IO_LCD_CS = 1u << 1, IO_FLASH_CS = 1u << 2,
                     IO_AMP = 1u << 3, IO_TP_RST = 1u << 6;
static const uint8_t IO_OUTPUTS = IO_LCD_RST | IO_LCD_CS | IO_FLASH_CS | IO_AMP | IO_TP_RST;

static bool    s_axpOk = false, s_expOk = false;
static uint8_t s_expOut = 0;
static uint32_t s_battAt = 0;
static bool rd2(uint8_t dev, uint8_t reg, uint8_t& hi, uint8_t& lo);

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
static bool expWrite(uint8_t out) {
    s_expOut = out;
    return wr(EXP, EXP_OUT, out);
}

// The 3.3 V rails. Voltages first, then the enables, so no rail ever comes
// up at whatever its register held. AXP173: DCDC1 and LDO4 are 25 mV steps
// from 0.7 V (0x26, 0x27), LDO2 and LDO3 100 mV steps from 1.8 V, sharing
// 0x28 (LDO2 the high nibble). 0x12's low four bits enable DCDC1, LDO4, LDO2
// and LDO3; the rest of it is left as it was.
static bool railsUp() {
    uint8_t v;
    if (!rd(AXP, 0x12, v)) return false;
    const uint8_t dc1 = (3300 - 700) / 25, ldo4 = (3300 - 700) / 25, ldo23 = (3300 - 1800) / 100;
    uint8_t r26 = 0, r27 = 0;
    bool ok = rd(AXP, 0x26, r26) && rd(AXP, 0x27, r27);
    ok = ok && wr(AXP, 0x26, (uint8_t)((r26 & 0x80) | dc1));
    ok = ok && wr(AXP, 0x27, (uint8_t)((r27 & 0x80) | ldo4));
    ok = ok && wr(AXP, 0x28, (uint8_t)((ldo23 << 4) | ldo23));
    ok = ok && wr(AXP, 0x12, (uint8_t)(v | 0x0F));
    // The battery voltage, battery current and VBUS voltage ADCs on (0x82
    // bits 7, 6, 3), for the battery readout.
    uint8_t adc = 0;
    if (rd(AXP, 0x82, adc)) wr(AXP, 0x82, (uint8_t)(adc | 0xC8));
    // Any PEK press left over from before this boot does not count.
    wr(AXP, 0x44, 0x03);
    uint8_t back = 0;
    rd(AXP, 0x12, back);
    Serial.printf("[meowkit] AXP173 rails: 0x12 0x%02X -> 0x%02X%s\n", v, back, (back & 0x0F) == 0x0F ? "" : " (NOT ALL ON)");
    return ok;
}

bool begin() {
    Wire.begin(PIN_SDA, PIN_SCL, 100000U);
    uint8_t v;
    s_axpOk = rd(AXP, 0x12, v);
    if (s_axpOk) s_axpOk = railsUp();
    else Serial.println("[meowkit] AXP173 (0x34) DID NOT ANSWER");
    delay(20);   // the rails settle

    // The expander: outputs set before they are made outputs, so nothing
    // glitches. Panel deselected and in reset, the flash deselected, the amp
    // off, the touch in reset.
    s_expOk = wr(EXP, EXP_POL, 0x00);
    s_expOk = s_expOk && expWrite(IO_LCD_CS | IO_FLASH_CS);
    s_expOk = s_expOk && wr(EXP, EXP_DIR, (uint8_t)~IO_OUTPUTS);
    if (!s_expOk) {
        Serial.println("[meowkit] PCA9557 (0x19) DID NOT ANSWER: no panel reset or chip select");
        return false;
    }
    delay(20);
    // Out of reset: the ST7789 wants 120 ms before its first command, the
    // FT6336 about 100.
    expWrite(s_expOut | IO_LCD_RST | IO_TP_RST);
    delay(120);
    uint8_t out = 0, dir = 0;
    rd(EXP, EXP_OUT, out); rd(EXP, EXP_DIR, dir);
    Serial.printf("[meowkit] PCA9557: panel and touch out of reset (out 0x%02X, dir 0x%02X)\n", out, dir);
    return s_axpOk;
}

void panelSelect() {
    if (!s_expOk) return;
    // The panel alone on its bus, so selected for good.
    expWrite(s_expOut & (uint8_t)~IO_LCD_CS);
    delay(2);
    uint8_t out = 0;
    rd(EXP, EXP_OUT, out);
    Serial.printf("[meowkit] panel selected (expander out 0x%02X)\n", out);
}

void panelResync() {
    if (!s_expOk) return;
    expWrite(s_expOut | IO_LCD_CS);
    expWrite(s_expOut & (uint8_t)~IO_LCD_CS);
    Serial.println("[meowkit] panel resynced (CS high, low)");
}

void report() {
    uint8_t in = 0, out = 0, pol = 0, dir = 0;
    const bool e = rd(EXP, 0x00, in) && rd(EXP, EXP_OUT, out) && rd(EXP, EXP_POL, pol) && rd(EXP, EXP_DIR, dir);
    Serial.printf("[meowkit] PCA9557 %s: in 0x%02X out 0x%02X pol 0x%02X dir 0x%02X (RST %d CS %d AMP %d TP_RST %d)\n",
                  e ? "ok" : "DID NOT ANSWER", in, out, pol, dir,
                  !!(out & IO_LCD_RST), !!(out & IO_LCD_CS), !!(out & IO_AMP), !!(out & IO_TP_RST));
    uint8_t r00 = 0, r01 = 0, r12 = 0, r26 = 0, r27 = 0, r28 = 0, r82 = 0, r44 = 0, hi = 0, lo = 0;
    const bool a = rd(AXP, 0x00, r00) && rd(AXP, 0x01, r01) && rd(AXP, 0x12, r12) && rd(AXP, 0x26, r26) &&
                   rd(AXP, 0x27, r27) && rd(AXP, 0x28, r28) && rd(AXP, 0x82, r82) && rd(AXP, 0x44, r44) && rd2(AXP, 0x78, hi, lo);
    Serial.printf("[meowkit] AXP173 %s: 00=%02X 01=%02X 12=%02X 26=%02X 27=%02X 28=%02X 82=%02X 44=%02X bat %02X%02X\n",
                  a ? "ok" : "DID NOT ANSWER", r00, r01, r12, r26, r27, r28, r82, r44, hi, lo);
    char b[24]; s_battAt = 0; batteryLine(b, sizeof b);
    Serial.printf("[meowkit] battery %s\n", b);
    scanBus();
}

void backlightAttach(uint8_t ch) {
    ledcSetup(ch, 5000, 8);
    ledcAttachPin(PIN_BL, ch);
    // ledcAttachPin() routed LEDC channel `ch` to the pin uninverted; route
    // it again with the output inverted. On the S3 every channel is a
    // low-speed one, LEDC_LS_SIG_OUT0_IDX + ch.
    gpio_matrix_out(PIN_BL, LEDC_LS_SIG_OUT0_IDX + ch, true, false);
}

void amp(bool on) {
    if (!s_expOk) return;
    const uint8_t want = on ? (uint8_t)(s_expOut | IO_AMP) : (uint8_t)(s_expOut & ~IO_AMP);
    if (want != s_expOut) expWrite(want);
}

// Resting LiPo, per cell: rough, but a percent that moves the right way.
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
static void battSample() {
    const uint32_t now = millis();
    if (s_battAt && now - s_battAt < 2000) return;
    s_battAt = now ? now : 1;
    if (!s_axpOk) { s_battHas = false; return; }
    uint8_t st = 0, ch = 0, hi = 0, lo = 0;
    if (!rd(AXP, 0x00, st) || !rd(AXP, 0x01, ch)) return;
    s_vbus    = (st & 0x20) != 0;   // VBUS present
    s_battHas = (ch & 0x20) != 0;   // a cell on the connector
    s_battChg = (ch & 0x40) != 0;   // charging now
    // 12 bits, 1.1 mV a step: the high byte, then the low nibble.
    if (rd2(AXP, 0x78, hi, lo)) s_battMv = (uint16_t)((((uint32_t)hi << 4) | (lo & 0x0F)) * 11 / 10);
    // Read 0 V just after boot: the ADC was only switched on in begin() and
    // has not sampled yet. Not a reading; ask again on the next call.
    if (s_battHas && s_battMv == 0) s_battAt = 0;
}

bool battery(uint8_t& pct, bool& charging) {
    battSample();
    if (!s_battHas) return false;
    pct = pctFromMv(s_battMv);
    charging = s_battChg;
    return true;
}

void batteryLine(char* out, size_t n) {
    battSample();
    if (!s_battHas) { snprintf(out, n, "%s", s_vbus ? "USB" : "NONE"); return; }
    snprintf(out, n, "%u%% %u.%02uV%s", (unsigned)pctFromMv(s_battMv),
             (unsigned)(s_battMv / 1000), (unsigned)(s_battMv % 1000 / 10), s_battChg ? "+" : "");
}

bool powerButtonPressed(uint32_t now) {
    static uint32_t at = 0;
    if (!s_axpOk || now - at < 100) return false;
    at = now;
    uint8_t irq = 0;
    if (!rd(AXP, 0x44, irq)) return false;
    if (!(irq & 0x03)) return false;
    wr(AXP, 0x44, irq & 0x03);   // write-one-to-clear, the PEK bits only
    return (irq & 0x02) != 0;    // bit 1 short press; bit 0 long
}

void powerOff() {
    uint8_t v = 0;
    if (!rd(AXP, 0x32, v)) return;
    Serial.println("[meowkit] power off");
    serialDrain();
    wr(AXP, 0x32, (uint8_t)(v | 0x80));
}

void scanBus() {
    char line[160];
    int n = snprintf(line, sizeof line, "[meowkit] I2C:");
    for (uint8_t a = 0x08; a < 0x78; a++) {
        Wire.beginTransmission(a);
        if (Wire.endTransmission() == 0 && n < (int)sizeof line - 6) n += snprintf(line + n, sizeof line - n, " %02X", a);
    }
    Serial.println(line);
}

}  // namespace MeowKit
#endif  // MEOWKIT
