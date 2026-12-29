#pragma once
#include "types.h"

namespace airpaper {
struct Storage;
// Palette indexed by the SR-EPD37 nibble, with 4 unused. RGB is the
// project's preview palette, not a colorimetric measurement of the panel.
extern const uint8_t Palette[7][3];
// After the decoder has joined, reuse ring storage for diffusion errors.
void render(const Photo &photo, Storage &memory);
} // namespace airpaper
