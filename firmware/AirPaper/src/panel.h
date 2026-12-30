#pragma once

#include "core/layout.h"
#include <stdint.h>

namespace airpaper {

// Interface shared by the hardware transport and a host-side bus recorder.
// start() supplies one DMA-safe staging buffer. stop() is mandatory even
// after partial startup. A send is synchronous and owns one CS pulse.
struct PanelBus {
    static constexpr size_t BlockBytes = 8 * PanelHeight / 2;

    virtual uint8_t *start() = 0;
    virtual bool stop() = 0;
    virtual bool resetLevel(bool high) = 0;
    virtual bool send(bool data, const uint8_t *bytes, size_t n) = 0;
    virtual bool ready() = 0;
    virtual uint32_t nowMs() = 0;
    virtual void pauseMs(uint32_t ms) = 0;
protected:
    ~PanelBus() = default;
};

// Exactly FrameSize bytes, row-major, even X in the high nibble.
// The only caller on-device is the application loop, once per successful image.
bool showPanel(const uint8_t *frame, PanelBus &bus);
#ifdef ARDUINO_ARCH_ESP32
bool showPanel(const uint8_t *frame);
#endif

} // namespace airpaper
