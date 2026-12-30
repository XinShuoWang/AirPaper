#include "core/workspace.h"
#include "image/places.h"
#include "image/render.h"
#include <cassert>
#include <cstdio>
#include <cstring>

using namespace airpaper;
static Storage memory;
static int ink(int x, int y) {
    return (memory.frame[240*y + x/2] >> ((x & 1) ? 0 : 4)) & 15;
}

// Count non-white pixels (or a specific ink) in a half-open rectangle.
static int count(int left, int top, int right, int bottom, int color = -1) {
    int total = 0;
    for (int y = top; y < bottom; ++y)
        for (int x = left; x < right; ++x) {
            int sample = ink(x, y);
            assert(sample == 0 || sample == 1 || sample == 3);
            if (color < 0 ? sample != 1 : sample == color) ++total;
        }
    return total;
}

static void captions() {
    Photo p{memory.rgb, 0, 0, 0, 0, "2026.08.16"};
    assert(places::nearby(p.gps).empty());
    assert(places::nearby({40.4168, -3.7038, true}) == u"马德里");
    assert(places::nearby({41.3874, 2.1686, true}) == u"巴塞罗那");
    assert(places::nearby({48.8584, 2.2945, true}) == u"巴黎");
    assert(places::nearby({30.25, 120.15, true}) == u"杭州");
    assert(places::nearby({39.9042, 116.4074, true}) == u"北京");
    // Keep the city label in outlying areas, never the district or airport.
    assert(places::nearby({30.05, 119.95, true}) == u"杭州");
    assert(places::nearby({31.14, 121.80, true}) == u"上海");
    assert(places::nearby({49.01, 2.55, true}) == u"巴黎");
    assert(places::nearby({22.55, 114.06, true}) == u"深圳");
    assert(places::nearby({22.31, 114.18, true}) == u"香港");
    assert(places::nearby({-33.87, 151.21, true}) == u"悉尼");
    assert(places::nearby({37.7749, -122.4194, true}) == u"旧金山");
    assert(places::nearby({-45.4321, -178.9012, true}).empty());
    render(p, memory.frame, memory.ring);
    uint8_t dateOnly[120 * 240];
    std::memcpy(dateOnly, memory.frame + 600 * 240, sizeof(dateOnly));
    p.gps = {-45.4321, -178.9012, true};
    render(p, memory.frame, memory.ring);
    assert(!std::memcmp(dateOnly, memory.frame + 600 * 240, sizeof(dateOnly)));
    p.gps = {31.2304, 121.4737, true};
    assert(places::nearby(p.gps) == u"上海");
    render(p, memory.frame, memory.ring);
    // Date, hollow red pin, and two Chinese characters on one centered line.
    int date = count(92, 646, 272, 674, 0);
    int pin = count(294, 646, 316, 674, 3);
    int city = count(328, 646, 388, 674, 0);
    assert(date > 100 && pin > 100 && city > 100);
    assert(ink(305, 646) == 3 && ink(305, 656) == 1 && ink(305, 672) == 3);
    assert(date + pin + city == count(0, 600, 480, 720));

    p.date[0] = 0;
    render(p, memory.frame, memory.ring);
    assert(count(193, 646, 215, 674, 3) == pin);
    assert(count(227, 646, 287, 674, 0) == city);
    assert(count(0, 600, 480, 720) == pin + city);

    p.gps = {0, 0, true};
    render(p, memory.frame, memory.ring);
    assert(count(0, 600, 480, 720) == 0);

    // A long city name gets its own line, within the photo margins.
    std::strcpy(p.date, "2026.08.16");
    p.gps = {53.062, 158.623, true};
    assert(places::nearby(p.gps) == u"堪察加彼得巴甫洛夫斯克");
    render(p, memory.frame, memory.ring);
    assert(count(150, 626, 330, 654) == date);
    assert(count(24, 666, 456, 694, 3) == pin);
    assert(count(24, 666, 456, 694, 0) > city);
    assert(count(24, 626, 456, 694) == count(0, 600, 480, 720));
}

int main() {
    captions();
    Photo p{memory.rgb, 0, 0, CanvasWidth, CanvasHeight, "2026.08.16"};
    // Exact primaries, including the unused panel code between red and blue.
    const int values[]{0, 1, 2, 3, 5, 6};
    const int colors[]{0, 7, 6, 4, 1, 2};
    for (int i = 0; i < CanvasWidth * CanvasHeight; ++i)
        for (int c = 0; c < 3; ++c)
            memory.rgb[3*i+c] = colors[i%6] & (4 >> c) ? 255 : 0;
    render(p, memory.frame, memory.ring);
    for (int y = 0; y < p.h; ++y)
        for (int x = 0; x < p.w; ++x)
            assert(ink(24+x, 24+y) == values[x%6]);
    assert(ink(240, 660) == 1);
    // Odd placement and width. A gray field should average half black / white.
    p = {memory.rgb, 15, 137, 401, 301, ""};
    std::memset(p.rgb, 127, PhotoSize);
    render(p, memory.frame, memory.ring);
    int black = 0;
    for (int y = 0; y < PanelHeight; ++y) {
        for (int x = 0; x < PanelWidth; ++x) {
            int color = ink(x, y);
            if (x < 39 || y < 161 || x >= 440 || y >= 462) assert(color == 1);
            assert(color == 0 || color == 1);
            if (!color) ++black;
        }
    }
    assert(black > 0.49 * p.w * p.h && black < 0.51 * p.w * p.h);
    std::puts("render: offline places, captions, six primaries, neutral halftones and margins passed");
}
