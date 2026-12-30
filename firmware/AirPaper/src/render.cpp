#include "render.h"
#include <algorithm>
#include <cstring>
#include <cstdlib>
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

void stamp(uint8_t *frame, const char *date) {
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
    stamp(frame, p.date);
}
} // namespace airpaper
