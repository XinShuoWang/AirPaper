#include "application.h"
#if !AIRPAPER_PANEL_CHECK
#include <Arduino.h>
#include <ESP32AWDL.h>
#include <ESP32Drop.h>
#include <esp_heap_caps.h>
#include <esp_timer.h>
#include <new>
#include "../receive/hooks.h"
#if !AIRPAPER_NO_PANEL
#include "../board/spi_panel.h"
#endif
#include "../image/render.h"

#ifndef ESP32DROP_AIRPAPER_STREAM
#error "Use the patched ESP32Drop library via tools/board.sh"
#endif
#if !CONFIG_IDF_TARGET_ESP32S3 || !defined(BOARD_HAS_PSRAM)
#error "AirPaper needs an ESP32-S3 with PSRAM enabled"
#endif

namespace airpaper::app {
static Storage *memory;
static Receiver *receiver;
static uint64_t bootMillis() { return esp_timer_get_time() / 1000; }

static void memoryReport() {
    Serial.printf("min_free internal=%u psram=%u\n",
        unsigned(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
        unsigned(heap_caps_get_minimum_free_size(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)));
}

#if AIRPAPER_NO_PANEL
// Zero until the listener task has started. It initializes TLS asynchronously.
// Sample from loop(), never from the radio or TLS task. Decoding can defer a
// sample, and the final upload count can arrive after we consume the photo.
static constexpr uint64_t ReportMs = 5000;
static uint64_t nextReport;

static void reportReception() {
    const auto now = bootMillis();
    if (!nextReport || now < nextReport) return;
    nextReport = now + ReportMs;
    AdStatus s{};
    ad_stats_read(&s);
    Serial.printf("mode=NO_PANEL boot_ms=%lu admission=%s tls_alg=%s largest_internal=%u\n",
        (unsigned long)now, airpaper_available() ? "open" : "closed",
        s.tls_alg ? s.tls_alg : "none",
        unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)));
    Serial.printf("drop query_seen=%u resp_tx=%u tcp_accept=%u tls_ok=%u discover_ok=%u "
                  "ask_ok=%u upload_ok=%u file_err=%u\n",
        unsigned(s.query_seen), unsigned(s.resp_tx), unsigned(s.tcp_accept), unsigned(s.tls_ok),
        unsigned(s.discover_ok), unsigned(s.ask_ok), unsigned(s.upload_ok), unsigned(s.file_err));
}
#endif

static void present() {
#if AIRPAPER_NO_PANEL
    // CRC-32/IEEE over the complete row-major frame, before SPI reordering.
    uint32_t crc = 0xffffffffu;
    for (uint8_t byte : memory->frame) {
        crc ^= byte;
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320u : 0u);
    }
    Serial.printf("panel=SKIPPED frame_bytes=%u frame_crc32=%08x\n",
                  unsigned(sizeof(memory->frame)), unsigned(~crc));
#else
    const auto start = bootMillis();
    PanelResult result;
    const bool ok = showPanel(memory->frame, &result);
    const auto elapsed = (unsigned long)(bootMillis() - start);
    if (ok) {
        Serial.printf("panel=ASLEEP elapsed_ms=%lu\n", elapsed);
    } else {
        Serial.printf("panel=ERROR stage=%s cleanup=%s elapsed_ms=%lu\n",
                      result.stageName(), result.cleanupName(), elapsed);
    }
#endif
    memoryReport();
}

void begin() {
    Serial.begin(115200);
#if AIRPAPER_NO_PANEL
    Serial.println("mode=NO_PANEL");
#else
    if (!setPanelIdle()) {
        Serial.println("Panel GPIO initialization failed, skipping reception");
        return;
    }
#endif
    void *block = heap_caps_malloc(sizeof(Storage),
                                  MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!block) {
        Serial.println("No PSRAM workspace, skipping refresh");
        return;
    }
    memory = new (block) Storage;
    static Receiver instance(*memory, bootMillis);
    if (awdl_begin() != ESP_OK ||
        ad_begin("AirPaper", Archive::MaxArchive) != 0) {
        Serial.println("AirDrop startup failed, skipping refresh");
        return;
    }
    receiver = &instance;
    bind(instance);
#if AIRPAPER_NO_PANEL
    nextReport = bootMillis() + ReportMs;
    Serial.printf("AirPaper listener task started, Everyone, window ends at %lu s from boot\n",
                  (unsigned long)(WindowMs / 1000));
#else
    Serial.printf("AirPaper ready, Everyone, window ends at %lu s from boot\n",
                  (unsigned long)(WindowMs / 1000));
#endif
    memoryReport();
}

void tick() {
#if AIRPAPER_NO_PANEL
    reportReception();
#endif
    if (!receiver) { delay(250); return; }
    static bool expired = false;
    if (!expired && bootMillis() >= WindowMs) {
        expired = true;
        Serial.println("Window closed to new uploads");
    }
    const auto *photo = receiver->poll();
    static unsigned previous = 0;
    const unsigned rejected = failures();
    if (rejected != previous) {
        previous = rejected;
        Serial.printf("rejected=%u format=%s elapsed_boot_ms=%lu\n", rejected,
                      lastRejectedFormat(), (unsigned long)bootMillis());
        memoryReport();
    }
    if (photo) {
        Serial.printf("original=%dx%d orientation=%d gps=%s\n", photo->originalWidth,
                      photo->originalHeight, photo->orientation, photo->gps.valid ? "present" : "none");
        Serial.printf("JPEG bytes=%u receive_ms=%lu ring_peak=%u rect=(%d,%d) %dx%d date=%s\n",
            unsigned(receiver->bytes()), (unsigned long)receiver->elapsed(),
            unsigned(receiver->peak()), frameX(photo->x), frameY(photo->y),
            photo->w, photo->h, photo->date[0] ? photo->date : "(none)");
        // poll() has consumed this boot's only update. Even a hardware
        // failure must not re-open the receiver or automatically refresh.
        render(*photo, memory->frame, memory->ring);
        present();
        receiver = nullptr; // the bound instance keeps rejecting subsequent uploads
    }
    delay(5);
}
} // namespace airpaper::app
#endif
