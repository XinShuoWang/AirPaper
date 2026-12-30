#pragma once
#include <stddef.h>

namespace airpaper {
// The JPEG decoder works in canvas coordinates. Rendering and diagnostics
// convert those coordinates to the portrait panel only at their boundaries.
constexpr int PanelWidth = 480, PanelHeight = 720;
constexpr int CanvasWidth = 432, CanvasHeight = 576;
constexpr int Margin = (PanelWidth - CanvasWidth) / 2;
constexpr int frameX(int x) { return Margin + x; }
constexpr int frameY(int y) { return Margin + y; }

constexpr int DateHeight = 18;
constexpr int DateTop = (frameY(CanvasHeight) + PanelHeight - DateHeight) / 2;
constexpr size_t PhotoSize = CanvasWidth * CanvasHeight * 3;
constexpr size_t FrameSize = PanelWidth * PanelHeight / 2;
static_assert(PanelWidth % 2 == 0 && Margin >= 0, "invalid packed frame");
static_assert(frameY(CanvasHeight) <= DateTop && DateTop + DateHeight <= PanelHeight,
              "date must fit below the photo");
} // namespace airpaper
