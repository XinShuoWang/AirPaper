#pragma once
#include "layout.h"
#include <stdint.h>

namespace airpaper {
constexpr size_t RingSize = 64 * 1024;
using Frame = uint8_t[FrameSize];

// The TLS writer and decoder must both finish before the renderer can
// construct its diffusion rows here. Alignment is a property of the buffer.
struct alignas(float) Scratch {
    uint8_t bytes[RingSize];
};

// One allocation in PSRAM per boot, independent of the source JPEG size.
struct Storage {
    Scratch ring;
    uint8_t rgb[PhotoSize];
    Frame frame;
};
static_assert(sizeof(Storage) == 984832, "recheck memory budget");
} // namespace airpaper
