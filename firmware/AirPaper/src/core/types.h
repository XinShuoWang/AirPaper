#pragma once
#include <stddef.h>
#include <stdint.h>

namespace airpaper {
struct Coordinates {
    double latitude = 0, longitude = 0;
    bool valid = false;
};

struct Photo {
    uint8_t *rgb;
    int x, y, w, h;
    char date[11];
    int orientation = 1, originalWidth = 0, originalHeight = 0;
    Coordinates gps{};
};
using Read = size_t (*)(void *, uint8_t *, size_t);
} // namespace airpaper
