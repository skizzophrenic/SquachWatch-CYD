// SquachWatch-CYD -- Tab5 bench build (TAB5_SDTEST): is the microSD slot where we think it is?
//
// Not part of the product build ([env:tab5] filters it out); [env:tab5-sdtest]
// builds only this file. Every few seconds it tries the card two ways and
// prints what happened, so a card can go in at any time:
//   1. SDMMC, 4-bit: CLK 43, CMD 44, D0 39, D1 40, D2 41, D3 42 -- slot 0's own pins on the P4.
//   2. SPI mode on the same pads, as M5Stack's Arduino example does it:
//      CS 42 (D3), SCK 43 (CLK), MOSI 44 (CMD), MISO 39 (D0), 25 MHz.
// On a mount it prints the card's size, its root, and a short read speed test.
#if defined(TAB5_SDTEST)
#include <Arduino.h>
#include <FS.h>
#include <SD.h>
#include <SD_MMC.h>
#include <SPI.h>

static void report(fs::FS& fs, const char* how, uint64_t bytes) {
    Serial.printf("[sdtest] %s: MOUNTED, card %llu MB\n", how, (unsigned long long)(bytes / (1024 * 1024)));
    File root = fs.open("/");
    int n = 0;
    for (File f = root.openNextFile(); f && n < 12; f = root.openNextFile(), n++)
        Serial.printf("[sdtest]   %s %s %lu\n", f.isDirectory() ? "dir " : "file", f.name(), (unsigned long)f.size());
    // a write, a read back, and a speed check on whatever the biggest file at the root is
    File w = fs.open("/sqw_sdtest.txt", FILE_WRITE);
    if (w) { w.print("squachwatch tab5 sd test"); w.close(); }
    File r = fs.open("/sqw_sdtest.txt", FILE_READ);
    Serial.printf("[sdtest]   write+read back: %s\n", r && r.size() == 24 ? "ok" : "FAILED");
    if (r) r.close();
    fs.remove("/sqw_sdtest.txt");
    static uint8_t buf[16384];
    File t = fs.open("/theater/tears_of_steel.sqr", FILE_READ);
    if (!t) { Serial.println("[sdtest]   no /theater/tears_of_steel.sqr to time"); return; }
    uint32_t t0 = millis(), got = 0;
    while (millis() - t0 < 3000) { int k = t.read(buf, sizeof buf); if (k <= 0) break; got += k; }
    t.close();
    const uint32_t ms = millis() - t0;
    Serial.printf("[sdtest]   read %lu KB in %lu ms = %lu KB/s\n", (unsigned long)(got / 1024), (unsigned long)ms, ms ? (unsigned long)(got * 1000ULL / ms / 1024) : 0UL);
}

void setup() {
    Serial.begin(115200);
    delay(1500);
    Serial.println("[sdtest] Tab5 microSD bench. Put a FAT32 card in at any time.");
}

void loop() {
    static int round = 0;
    Serial.printf("[sdtest] --- round %d ---\n", ++round);
    // 1. SDMMC, 4-bit
    SD_MMC.setPins(43, 44, 39, 40, 41, 42);
    if (SD_MMC.begin("/sdmmc", false, false, 20000)) {
        report(SD_MMC, "SDMMC 4-bit @20 MHz", SD_MMC.cardSize());
        SD_MMC.end();
    } else {
        Serial.println("[sdtest] SDMMC 4-bit: no mount");
        SD_MMC.end();
        // 1b. SDMMC, 1-bit
        SD_MMC.setPins(43, 44, 39);
        if (SD_MMC.begin("/sdmmc", true, false, 20000)) {
            report(SD_MMC, "SDMMC 1-bit @20 MHz", SD_MMC.cardSize());
            SD_MMC.end();
        } else { Serial.println("[sdtest] SDMMC 1-bit: no mount"); SD_MMC.end(); }
    }
    // 2. SPI mode
    SPI.begin(43, 39, 44, 42);
    if (SD.begin(42, SPI, 25000000, "/sdspi")) {
        report(SD, "SPI @25 MHz", SD.cardSize());
        SD.end();
    } else { Serial.println("[sdtest] SPI: no mount"); SD.end(); }
    SPI.end();
    delay(4000);
}
#endif
