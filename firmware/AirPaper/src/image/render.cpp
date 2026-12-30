#include "render.h"
#include "places.h"
#include <algorithm>
#include <cstring>
#include <cstdlib>
#include <iterator>
#include <new>

namespace airpaper {
const uint8_t Palette[7][3] = {
    {30,32,33}, {245,243,233}, {248,196,38}, {202,43,32},
    {0,0,0}, {36,83,159}, {30,133,76}
};

namespace {
void pixel(uint8_t *frame, int x, int y, uint8_t ink) {
    auto &p = frame[y * (PanelWidth / 2) + x / 2];
    p = (x & 1) ? (p & 0xf0) | ink : (p & 0x0f) | (ink << 4);
}

// Seven columns, nine rows. Dates use a narrower dot. Render at 2x without
// antialiasing so the six-color halftone cannot leak into the white border.
constexpr uint8_t digits[][9] = {
    {62,65,65,65,65,65,65,65,62}, {8,24,40,8,8,8,8,8,62},
    {62,65,1,2,4,8,16,32,127},    {62,65,1,1,30,1,1,65,62},
    {2,6,10,18,34,66,127,2,2},    {127,64,64,126,1,1,1,65,62},
    {30,32,64,126,65,65,65,65,62},{127,1,2,4,8,16,16,16,16},
    {62,65,65,65,62,65,65,65,62}, {62,65,65,65,63,1,1,2,60}
};

void dateOnly(uint8_t *frame, const char *date) {
    if (!date[0]) return;
    constexpr int width = 8 * 14 + 2 * 4 + 9 * 4;
    int x = (PanelWidth - width) / 2;
    for (int i = 0; i < 10; ++i) {
        if (date[i] == '.') {
            for (int j = 0; j < 4; ++j)
                for (int k = 0; k < 4; ++k) pixel(frame, x + j, DateTop + DateHeight - 4 + k, 0);
            x += 8;
        } else {
            const auto &glyph = digits[date[i] - '0'];
            for (int row = 0; row < DateHeight; ++row)
                for (int col = 0; col < 14; ++col)
                    if (glyph[row / 2] & (64 >> (col / 2)))
                        pixel(frame, x + col, DateTop + row, 0);
            x += 18;
        }
    }
}

// The date and city use the same handwritten glyphs. The pin is drawn directly
// in panel red, leaving its center and the surrounding margin paper white.
void letter(uint8_t *frame, char16_t c, int center, int top) {
    const auto rows = places::glyph(c);
    if (!rows) return;
    for (int y = 0; y < places::Cell; ++y)
        for (int x = 0; x < places::Cell; ++x)
            if (rows[y] & (1u << (places::Cell - 1 - x)))
                pixel(frame, center - places::Cell / 2 + x, top + y, 0);
}

constexpr int PinWidth = 22;
void pin(uint8_t *frame, int left, int top) {
    // Symmetric half-widths, one pair of spans per row.
    constexpr uint8_t outer[] = {3,5,7,8,9,10,10,11,11,11,11,11,11,10,10,9,9,8,7,6,6,5,4,3,2,2,1};
    constexpr uint8_t hole[] = {0,0,0,0,0,2,4,5,5,6,6,5,5,4,2};
    for (int y = 0; y < int(std::size(outer)); ++y) {
        const int from = y < int(std::size(hole)) ? hole[y] : 0;
        for (int x = from; x < outer[y]; ++x) {
            pixel(frame, left + PinWidth / 2 - 1 - x, top + y, 3);
            pixel(frame, left + PinWidth / 2 + x, top + y, 3);
        }
    }
}

void stamp(uint8_t *frame, const Photo &p) {
    const auto name = places::nearby(p.gps);
    if (name.empty()) {
        dateOnly(frame, p.date);
        return;
    }

    constexpr int top = DateTop + (DateHeight - places::Cell) / 2;
    constexpr int dateGap = 22, pinGap = 12;
    constexpr int digit = 20, dot = 10, lineOffset = 20;
    constexpr int dateWidth = 8 * digit + 2 * dot;
    constexpr int maxText = CanvasWidth - PinWidth - pinGap;
    static_assert(14 * places::Cell <= maxText, "longest city name must fit next to pin");
    const int spacing = int(name.size()) * (places::Cell + 4) <= maxText ? 4 : 0;
    const int cityWidth = int(name.size()) * (places::Cell + spacing) - spacing;
    const int locationWidth = PinWidth + pinGap + cityWidth;
    const int total = dateWidth + dateGap + locationWidth;
    const bool wrap = p.date[0] && total > CanvasWidth;
    int x = (PanelWidth - locationWidth) / 2;
    if (p.date[0]) {
        int dx = (PanelWidth - (wrap ? dateWidth : total)) / 2;
        for (char c : std::string_view(p.date)) {
            int advance = c == '.' ? dot : digit;
            letter(frame, c, dx + advance / 2, top - (wrap ? lineOffset : 0));
            dx += advance;
        }
        if (!wrap) x = dx + dateGap;
    }
    const int y = top + (wrap ? lineOffset : 0);
    pin(frame, x, y);
    x += PinWidth + pinGap;
    for (char16_t c : name) {
        letter(frame, c, x + places::Cell / 2, y);
        x += places::Cell + spacing;
    }
}

// Only six ideal cube corners exist. Cyan and magenta are outside their
// convex hull. Bring such colors toward gray before quantization, with
// a little headroom for the error carried from the previous pixel.
struct Rgb { float c[3]; };

uint8_t quantize(const uint8_t *rgb, Rgb &error) {
    const auto bounds = std::minmax({int(rgb[0]), int(rgb[1]), int(rgb[2])});
    const float middle = (bounds.first + bounds.second) * 0.5f;
    const int extent = rgb[2] + std::abs(rgb[0] - rgb[1]);
    const float chroma = extent <= 255 ? 1.0f : (255 - middle) * 0.9f / (extent - middle);
    int low = 255, high = 0;
    for (int c = 0; c < 3; ++c) {
        int sample = int(middle + chroma * (rgb[c] - middle) + 0.5f);
        low = std::min(low, sample);
        high = std::max(high, sample);
        error.c[c] = std::clamp(sample + error.c[c], 0.0f, 255.0f);
    }
    auto &v = error.c;
    uint8_t ink;
    if (high - low < 40) {
        // Keep the gray ramp and shadows free of isolated colored dots.
        float y = 0.2126f*v[0] + 0.7152f*v[1] + 0.0722f*v[2];
        v[0] = v[1] = v[2] = y;
        ink = y > 127.5f;
    } else {
        // Squared RGB distance with the common term removed. Turning
        // one channel from 0 to 255 changes d^2 / 255 by 255 - 2*v.
        float r = 255 - 2*v[0], g = 255 - 2*v[1], b = 255 - 2*v[2];
        const float scores[] = {0, r+g+b, r+g, r, 1000, b, g};
        ink = uint8_t(std::min_element(scores, scores + 7) - scores);
    }
    constexpr int mask[] = {0, 7, 6, 4, 0, 1, 2};
    for (int c = 0; c < 3; ++c)
        if (mask[ink] & (4 >> c)) v[c] -= 255;
    return ink;
}

struct Diffusion { Rgb lines[2][CanvasWidth + 2]; };
static_assert(alignof(Diffusion) <= alignof(Scratch), "misaligned scratch");
static_assert(sizeof(Diffusion) <= RingSize, "scratch must fit the idle JPEG ring");
} // namespace

void render(const Photo &p, Frame &frame, Scratch &scratch) {
    std::memset(frame, 0x11, FrameSize);
    // Serpentine Floyd-Steinberg. The two guard pixels absorb edge errors.
    auto *e = new (scratch.bytes) Diffusion{};
    for (int y = 0; y < p.h; ++y) {
        auto &row = e->lines[y & 1];
        auto &next = e->lines[(y & 1) ^ 1];
        std::memset(next, 0, sizeof(next));
        const int step = (y & 1) ? -1 : 1;
        for (int x = step == 1 ? 0 : p.w - 1; x >= 0 && x < p.w; x += step) {
            const uint8_t *rgb = p.rgb + 3 * ((y + p.y) * CanvasWidth + p.x + x);
            const int i = x + 1;
            Rgb residual = row[i];
            pixel(frame, frameX(p.x + x), frameY(p.y + y), quantize(rgb, residual));
            for (int c = 0; c < 3; ++c) {
                float unit = residual.c[c] * 0.0625f;
                row[i + step].c[c]  += 7 * unit;
                next[i - step].c[c] += 3 * unit;
                next[i].c[c]        += 5 * unit;
                next[i + step].c[c] += unit;
            }
        }
    }
    stamp(frame, p);
}
} // namespace airpaper
