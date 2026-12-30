// Optional cross-check. Build against the SR repository, never linked into firmware.
#include "core/workspace.h"
#include "image/render.h"
extern "C" {
#include "image_style.h"
}
#include <cassert>
#include <cstdio>
#include <random>
#include <vector>

using namespace airpaper;

int main() {
    static Storage memory;
    std::vector<uint8_t> work(image_style_workspace_bytes(CanvasWidth)), ref(PhotoSize / 6);
    Photo p{memory.rgb, 0, 0, CanvasWidth, CanvasHeight, {}};
    std::mt19937 random(14);
    for (int i = 0; i < 5; ++i) {
        for (int y = 0; y < p.h; ++y) {
            for (int x = 0; x < p.w; ++x) {
                auto *rgb = memory.rgb + (y * p.w + x) * 3;
                if (i == 0) {
                    rgb[0] = x * 255 / (p.w - 1);
                    rgb[1] = y * 255 / (p.h - 1);
                    rgb[2] = (x + y) * 255 / (p.w + p.h - 2);
                } else if (i == 1) {
                    rgb[0] = rgb[1] = rgb[2] = x * 255 / (p.w - 1);
                } else {
                    for (int c = 0; c < 3; ++c) rgb[c] = random() & 255;
                }
            }
        }
        render(p, memory.frame, memory.ring);
        assert(image_style_render(p.rgb, PhotoSize, p.w, p.h, IMAGE_STYLE_NATURAL,
                                  ref.data(), ref.size(), work.data(), work.size(), nullptr, nullptr));
        for (int y = 0; y < p.h; ++y)
            for (int x = 0; x < p.w / 2; ++x)
                assert(ref[y*p.w/2 + x] == memory.frame[(24+y)*PanelWidth/2 + 12+x]);
    }
    std::puts("Natural: all five reference frames match the 432 x 576 photo area");
}
