#if defined(CROWPANEL_P4_RADIOTEST)
#include <Arduino.h>
#include <esp_chip_info.h>
#include <esp_netif.h>
#include <esp_event.h>
#include <esp_wifi.h>
#include <Preferences.h>
extern "C" {
#include "esp_hosted.h"
#include "serial_flush.h"
#include "esp_hosted_transport_config.h"
#include "esp_hosted_ota.h"
#if defined(CROWPANEL_P4_C6_WRITE)
extern const uint8_t c6_image_start[] asm("_binary_tools_tab5_c6_c6_radio_bin_start");
extern const uint8_t c6_image_end[]   asm("_binary_tools_tab5_c6_c6_radio_bin_end");
#endif
}

namespace {
const int SDIO_CLK = 18, SDIO_CMD = 19, SDIO_D0 = 17, SDIO_D1 = 16, SDIO_D2 = 15, SDIO_D3 = 14;
#ifndef CROWPANEL_P4_C6_RESET
#define CROWPANEL_P4_C6_RESET 32
#endif
volatile uint32_t s_helloAt = 0;
char s_tag[17] = "";

void onHello(uint32_t, const uint8_t* d, size_t n, void*) {
    if (n < 16) return;
    memcpy(s_tag, d, 16);
    s_tag[16] = 0;
    s_helloAt = millis() ? millis() : 1;
}

void probe() {
    esp_chip_info_t ci;
    esp_chip_info(&ci);
    Serial.printf("[probe] P4 rev v%u.%u, heap %lu, psram %lu\n", (unsigned)(ci.revision / 100), (unsigned)(ci.revision % 100),
                  (unsigned long)ESP.getFreeHeap(), (unsigned long)ESP.getFreePsram());

    struct esp_hosted_sdio_config cfg = INIT_DEFAULT_HOST_SDIO_CONFIG();
    Serial.printf("[probe] core default: slot %u, %u-bit, %lu kHz, clk %d cmd %d d0-3 %d %d %d %d, reset %d\n",
                  (unsigned)cfg.slot, (unsigned)cfg.bus_width, (unsigned long)cfg.clock_freq_khz, cfg.pin_clk.pin, cfg.pin_cmd.pin,
                  cfg.pin_d0.pin, cfg.pin_d1.pin, cfg.pin_d2.pin, cfg.pin_d3.pin, cfg.pin_reset.pin);
    cfg.pin_clk.pin = SDIO_CLK; cfg.pin_cmd.pin = SDIO_CMD;
    cfg.pin_d0.pin = SDIO_D0; cfg.pin_d1.pin = SDIO_D1; cfg.pin_d2.pin = SDIO_D2; cfg.pin_d3.pin = SDIO_D3;
    cfg.pin_reset.pin = CROWPANEL_P4_C6_RESET;
    cfg.bus_width = 4;
    Serial.printf("[probe] using: slot %u, %u-bit, %lu kHz, clk %d cmd %d d0-3 %d %d %d %d, reset %d\n",
                  (unsigned)cfg.slot, (unsigned)cfg.bus_width, (unsigned long)cfg.clock_freq_khz, cfg.pin_clk.pin, cfg.pin_cmd.pin,
                  cfg.pin_d0.pin, cfg.pin_d1.pin, cfg.pin_d2.pin, cfg.pin_d3.pin, cfg.pin_reset.pin);
    esp_err_t e = (esp_err_t)esp_hosted_sdio_set_config(&cfg);
    Serial.printf("[probe] sdio_set_config: %s\n", esp_err_to_name(e));
    e = esp_hosted_init();
    Serial.printf("[probe] esp_hosted_init: %s\n", esp_err_to_name(e));
    if (e != ESP_OK) return;
    for (uint8_t attempt = 1; attempt <= 2; attempt++) {
        const uint32_t t0 = millis();
        e = esp_hosted_connect_to_slave();
        Serial.printf("[probe] connect attempt %u: %s (%lu ms)\n", (unsigned)attempt, esp_err_to_name(e), (unsigned long)(millis() - t0));
        if (e == ESP_OK) break;
        delay(3000);
    }
    if (e != ESP_OK) { Serial.println("[probe] RESULT: no link"); return; }

    esp_hosted_coprocessor_fwver_t v = {};
    e = esp_hosted_get_coprocessor_fwversion(&v);
    Serial.printf("[probe] C6 esp-hosted version: %s %lu.%lu.%lu\n", esp_err_to_name(e),
                  (unsigned long)v.major1, (unsigned long)v.minor1, (unsigned long)v.patch1);

    e = esp_hosted_register_custom_callback(0x5181, onHello, nullptr);
    Serial.printf("[probe] register hello handler: %s\n", esp_err_to_name(e));
    const uint8_t q = '?';
    e = esp_hosted_send_custom_data(0x5103, &q, 1);
    Serial.printf("[probe] custom message send: %s\n", esp_err_to_name(e));
    if (e == ESP_OK) {
        const uint32_t t0 = millis();
        while (!s_helloAt && millis() - t0 < 2000) delay(10);
        Serial.printf("[probe] sniff hello: %s\n", s_helloAt ? s_tag : "(no answer)");
    }
#if defined(CROWPANEL_P4_C6_WRITE)
    if (!s_helloAt) {
        Preferences p;
        p.begin("cp4c6", false);
        const uint8_t tries = p.getUChar("tries", 0);
        const uint32_t total = (uint32_t)(c6_image_end - c6_image_start);
        Serial.printf("[write] C6 image %lu bytes, first byte %02x, earlier writes %u\n", (unsigned long)total, c6_image_start[0], (unsigned)tries);
        if (tries >= 1) {
            Serial.println("[write] already written once without a hello: not writing again");
        } else if (total < 200000 || total > 1920u * 1024u || c6_image_start[0] != 0xE9) {
            Serial.println("[write] the image looks wrong: not writing");
        } else {
            p.putUChar("tries", (uint8_t)(tries + 1));
            e = esp_hosted_slave_ota_begin();
            Serial.printf("[write] ota begin: %s\n", esp_err_to_name(e));
            static uint8_t buf[1400];
            uint32_t done = 0, nextPct = 10;
            while (e == ESP_OK && done < total) {
                const uint32_t n = total - done < sizeof buf ? total - done : (uint32_t)sizeof buf;
                memcpy(buf, c6_image_start + done, n);
                e = esp_hosted_slave_ota_write(buf, n);
                done += n;
                if (done * 100 / total >= nextPct) { Serial.printf("[write] %lu%%\n", (unsigned long)(done * 100 / total)); nextPct += 10; }
            }
            Serial.printf("[write] wrote %lu of %lu: %s\n", (unsigned long)done, (unsigned long)total, esp_err_to_name(e));
            if (e == ESP_OK) {
                e = esp_hosted_slave_ota_end();
                Serial.printf("[write] ota end: %s\n", esp_err_to_name(e));
            }
            if (e == ESP_OK) {
                e = esp_hosted_slave_ota_activate();
                Serial.printf("[write] activate: %s\n", esp_err_to_name(e));
                Serial.println("[write] RESULT: written, restarting to check the hello");
                p.end();
                serialFlush();
                delay(500);
                ESP.restart();
            }
        }
        p.end();
    } else {
        Preferences p;
        p.begin("cp4c6", false);
        p.putUChar("tries", 0);
        p.end();
        Serial.println("[write] the C6 already answers as SquachWatch's radio: nothing to write");
    }
#endif

    esp_netif_init();
    esp_event_loop_create_default();
    esp_netif_create_default_wifi_sta();
    wifi_init_config_t wcfg = WIFI_INIT_CONFIG_DEFAULT();
    wcfg.nvs_enable = 0;
    const esp_err_t ei = esp_wifi_init(&wcfg);
    const esp_err_t es = ei == ESP_OK ? esp_wifi_set_storage(WIFI_STORAGE_RAM) : ei;
    const esp_err_t em = ei == ESP_OK ? esp_wifi_set_mode(WIFI_MODE_STA) : ei;
    const esp_err_t et = em == ESP_OK ? esp_wifi_start() : em;
    Serial.printf("[probe] C6 wifi: init %s, storage %s, mode %s, start %s\n", esp_err_to_name(ei), esp_err_to_name(es),
                  esp_err_to_name(em), esp_err_to_name(et));
    if (et == ESP_OK) {
        wifi_scan_config_t sc = {};
        const uint32_t t0 = millis();
        e = esp_wifi_scan_start(&sc, true);
        uint16_t n = 0;
        esp_wifi_scan_get_ap_num(&n);
        Serial.printf("[probe] wifi scan: %s, %u networks in %lu ms\n", esp_err_to_name(e), (unsigned)n, (unsigned long)(millis() - t0));
        esp_wifi_clear_ap_list();
    }
    Serial.println("[probe] RESULT: link up");
}
}

void setup() {
    Serial.begin(115200);
    delay(500);
    Serial.println("\n[probe] CrowPanel P4 radio probe: reads only, writes nothing to the C6");
    probe();
    Serial.println("[probe] done");
}

void loop() { delay(1000); }
#endif
