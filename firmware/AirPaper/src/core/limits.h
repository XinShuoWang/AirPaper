#pragma once
#include <stddef.h>
#include <stdint.h>

namespace airpaper {
// Admission uses time since boot. The per-transfer clock starts at open().
constexpr uint64_t WindowMs = 600000;
constexpr uint64_t TransferMs = 30 * 60 * 1000;
constexpr size_t MaxPhotoBytes = 32u * 1024 * 1024;
constexpr size_t MaxArchiveBytes = 36u * 1024 * 1024;
constexpr uint32_t MaxPixels = 64000000;
constexpr int MaxEdge = 16384;
} // namespace airpaper
