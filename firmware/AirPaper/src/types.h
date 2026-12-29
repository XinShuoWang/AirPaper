#pragma once
#include <stddef.h>
#include <stdint.h>

namespace airpaper {
constexpr int CanvasWidth = 432, CanvasHeight = 576;
constexpr int PanelWidth = 480, PanelHeight = 720;
constexpr size_t PhotoSize = CanvasWidth * CanvasHeight * 3;
constexpr size_t FrameSize = PanelWidth * PanelHeight / 2;
struct Photo {
    uint8_t *rgb;
    int x, y, w, h;
    char date[11];
    int orientation = 1, originalWidth = 0, originalHeight = 0;
};
using Read = size_t (*)(void *, uint8_t *, size_t);
} // namespace airpaper
