#pragma once
#include "../core/types.h"
#include <string_view>

namespace airpaper::places {
// Returns an empty view if there is no GPS fix or no nearby place on file.
std::u16string_view nearby(const Coordinates &gps);

constexpr int Cell = 28;
// Rows of a monochrome square, most significant pixel on the left.
const uint32_t *glyph(char16_t character);
} // namespace airpaper::places
