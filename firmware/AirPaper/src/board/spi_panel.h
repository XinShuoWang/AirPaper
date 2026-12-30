#pragma once
#include "../display/panel.h"

#if defined(ARDUINO_ARCH_ESP32) && !AIRPAPER_NO_PANEL
namespace airpaper {
// Establish inactive levels before reception and after releasing SPI.
bool setPanelIdle();
// Construct a board-specific bus for one complete refresh and sleep cycle.
bool showPanel(const uint8_t *frame, PanelResult *result = nullptr);
} // namespace airpaper
#endif
