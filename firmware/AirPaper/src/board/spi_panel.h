#pragma once
#include <stdint.h>

#if defined(ARDUINO_ARCH_ESP32) && !AIRPAPER_NO_PANEL
namespace airpaper {
// Construct a board-specific bus for one complete power / refresh cycle.
bool showPanel(const uint8_t *frame);
} // namespace airpaper
#endif
