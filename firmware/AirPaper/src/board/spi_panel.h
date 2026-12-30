#pragma once
#include "../display/panel.h"

#if defined(ARDUINO_ARCH_ESP32) && !AIRPAPER_NO_PANEL
namespace airpaper {
// Construct a board-specific bus for one complete power / refresh cycle.
bool showPanel(const uint8_t *frame, PanelResult *result = nullptr);
} // namespace airpaper
#endif
