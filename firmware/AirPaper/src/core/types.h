#pragma once
#include <stddef.h>
#include <stdint.h>

namespace airpaper {
struct Photo {
    uint8_t *rgb;
    int x, y, w, h;
    char date[11];
    int orientation = 1, originalWidth = 0, originalHeight = 0;
};
using Read = size_t (*)(void *, uint8_t *, size_t);
} // namespace airpaper
