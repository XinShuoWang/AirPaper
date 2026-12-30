#pragma once
#include <Arduino.h>
#include <cstring>
#include <esp_heap_caps.h>
#include <esp_timer.h>
#include "../board/spi_panel.h"

namespace airpaper::app {
namespace panel_check {
inline bool armed;
inline int matched;
inline int64_t nextPrompt;

// Draw directly in packed pixel pairs. All box edges fall on even X.
inline void draw(uint8_t *frame) {
    static_assert(PanelWidth == 480 && PanelHeight == 720, "adjust the calibration chart");
    auto box = [frame](int x, int y, int w, int h, int ink) {
        for (int row = y; row < y + h; ++row)
            std::memset(frame + (row * PanelWidth + x) / 2, ink * 0x11, w / 2);
    };
    std::memset(frame, 0, FrameSize);
    box(4, 4, 472, 712, 1);
    box(20, 92, 440, 536, 0);
    constexpr int bars[] = {0, 1, 2, 3, 5, 6}; // Black, white, yellow, red, blue, green.
    for (int i = 0; i < 6; ++i) box(24, 96 + i * 88, 432, 88, bars[i]);

    // Up arrow and one to four squares clockwise from top left.
    for (int i = 1; i <= 18; ++i) box(240 - i * 2, 12 + i * 2, i * 4, 2, 0);
    box(230, 50, 20, 26, 0);
    for (int corner = 0; corner < 4; ++corner) {
        const bool left = corner == 0 || corner == 3;
        for (int i = 0; i <= corner; ++i)
            box(left ? 20 + i * 32 : 438 - i * 32, corner < 2 ? 32 : 666, 22, 22, 0);
    }
}

inline void run() {
    armed = false; // Even allocation or bus failures consume this boot's one attempt.
    auto *frame = static_cast<uint8_t *>(
        heap_caps_malloc(FrameSize, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (!frame) {
        Serial.println("panel=ERROR stage=psram cleanup=SKIPPED");
        return;
    }
    draw(frame);
    Serial.println("panel=REFRESHING keep USB connected");
    const auto start = esp_timer_get_time();
    PanelResult result;
    const bool ok = showPanel(frame, &result);
    const auto elapsed = (unsigned long)((esp_timer_get_time() - start) / 1000);
    heap_caps_free(frame);
    if (ok) {
        Serial.printf("panel=ASLEEP elapsed_ms=%lu\n", elapsed);
    } else {
        Serial.printf("panel=ERROR stage=%s cleanup=%s elapsed_ms=%lu\n",
                      result.stageName(), result.cleanupName(), elapsed);
    }
}
} // namespace panel_check

inline void begin() {
    Serial.begin(115200);
    panel_check::matched = 0;
    panel_check::nextPrompt = 0;
    panel_check::armed = setPanelIdle();
    if (!panel_check::armed) Serial.println("mode=PANEL_CHECK panel=ERROR stage=idle cleanup=SKIPPED");
}

inline void tick() {
    using namespace panel_check;
    if (!armed) { delay(250); return; }
    const auto now = esp_timer_get_time();
    if (now >= nextPrompt) {
        Serial.println("mode=PANEL_CHECK send TEST + LF to overwrite the screen once");
        nextPrompt = now + 10000000;
    }
    // Require TEST followed by LF or CRLF. A malformed line stays invalid
    // through its newline, even if it ends in TEST or overflows a UART packet.
    for (int budget = 64; budget && Serial.available() > 0; --budget) {
        const int c = Serial.read();
        if (c < 0) break;
        if (c == '\n') {
            const bool accepted = matched == 4 || matched == 5;
            matched = 0;
            if (accepted) { run(); return; }
        } else if (matched >= 0 && matched < 5 && c == "TEST\r"[matched]) {
            ++matched;
        } else {
            matched = -1;
        }
    }
    delay(5);
}
} // namespace airpaper::app
