#include "places.h"
#include "places_data.h"
#include <algorithm>
#include <cmath>
#include <iterator>

namespace airpaper::places {
std::u16string_view nearby(const Coordinates &gps) {
    if (!gps.valid) return {};
    // Search up to 40 km for large metro areas, 20 km for other cities.
    // The table uses 0.01 degrees, or roughly 1.112 km north to south.
    constexpr double radius = 40.0 / 1.112, localRadius = 20.0 / 1.112;
    const double lat = gps.latitude * 100, lon = gps.longitude * 100;
    const auto first = std::lower_bound(std::begin(Cities), std::end(Cities), lat - radius,
        [](const Place &p, double south) { return p.latitude < south; });
    // Local equirectangular distance, wrapping longitude at the antimeridian.
    const double scale = std::cos(gps.latitude * (3.141592653589793 / 180));
    double best = radius * radius;
    std::u16string_view name;
    for (auto p = first; p != std::end(Cities) && p->latitude <= lat + radius; ++p) {
        const double delta = std::abs(p->longitude - lon);
        const double dx = std::min(delta, 36000 - delta) * scale;
        const double dy = p->latitude - lat;
        const double distance = dx * dx + dy * dy;
        if (distance < best && (p->metro || distance < localRadius * localRadius)) {
            best = distance;
            name = p->name;
        }
    }
    return name;
}

const uint32_t *glyph(char16_t character) {
    static_assert(std::size(Characters) == std::size(Glyphs) + 1);
    static_assert(std::size(Glyphs[0]) == Cell);
    const auto end = std::end(Characters) - 1; // Exclude trailing NUL.
    const auto it = std::lower_bound(Characters, end, character);
    return it != end && *it == character ? Glyphs[it - Characters] : nullptr;
}
} // namespace airpaper::places
