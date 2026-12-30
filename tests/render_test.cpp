#include "core/workspace.h"
#include "image/render.h"
#include <cassert>
#include <cstdio>
#include <cstring>

using namespace airpaper;
static Storage memory;
static int ink(int x, int y) {
    return (memory.frame[240*y + x/2] >> ((x & 1) ? 0 : 4)) & 15;
}

int main() {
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
    std::puts("render: six primaries, neutral halftones, odd bounds and clear margins passed");
}
