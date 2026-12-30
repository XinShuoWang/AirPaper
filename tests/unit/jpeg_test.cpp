#include "image/jpeg.h"

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <iterator>
#include <random>
#include <vector>

namespace {
using namespace airpaper;
using Bytes = std::vector<uint8_t>;
struct Input {
    const Bytes &jpeg;
    size_t used;
    size_t chunk;
};


size_t next(void *ctx, uint8_t *dst, size_t count) {
    Input &s = *static_cast<Input *>(ctx);
    count = std::min({count, s.chunk, s.jpeg.size() - s.used});
    if (count) std::memcpy(dst, s.jpeg.data() + s.used, count);
    s.used += count;
    return count;
}

// Mutation testing checks safety and layout bounds. Some edits leave valid JPEGs.
int mutate(int n) {
    Bytes seed(std::istreambuf_iterator<char>(std::cin), {});
    if (seed.empty()) return 2;
    std::mt19937 rng{42};
    Bytes canvas(PhotoSize);
    Photo p{};
    p.rgb = canvas.data();
    int accepted = 0;
    for (int i = 0; i < n; i++) {
        auto bytes = seed;
        int edits = rng() % 5 + 1;
        for (int j = 0; j < edits && !bytes.empty(); ++j) {
            size_t index = rng() % bytes.size();
            switch (rng() % 8) {
            case 0: bytes.erase(bytes.begin() + index); break;
            case 1: bytes.insert(bytes.begin() + index, uint8_t(rng())); break;
            case 2: bytes.resize(index); break;
            case 3: bytes[index] = uint8_t(rng()); break;
            default: bytes[index] ^= uint8_t(1 << (rng() % 8));
            }
        }
        Input s{bytes, 0, 1 + rng() % 2048};
        if (decode(next, &s, p)) {
            ++accepted;
            assert(s.used == bytes.size());
            assert(p.w > 0 && p.h > 0 && p.x >= 0 && p.y >= 0);
            assert(p.x + p.w <= CanvasWidth && p.y + p.h <= CanvasHeight);
            if (p.gps.valid) {
                assert(p.gps.latitude >= -90 && p.gps.latitude <= 90);
                assert(p.gps.longitude >= -180 && p.gps.longitude <= 180);
            }
        }
    }
    std::cout << n << " mutations, " << accepted << " decodable\n";
    return 0;
}
} // namespace

static size_t input(void *ctx, uint8_t *dst, size_t n) {
    return std::fread(dst, 1, std::min(n, *static_cast<size_t *>(ctx)), stdin);
}

int main(int argc, char **argv) {
    if (argc == 3 && !std::strcmp(argv[1], "--mutate")) return mutate(std::atoi(argv[2]));
    size_t limit = argc > 1 ? std::strtoul(argv[1], nullptr, 10) : 1024;
    std::vector<uint8_t> storage(airpaper::PhotoSize);
    airpaper::Photo p{};
    p.rgb = storage.data();
    // Absent or invalid metadata must clear a previous photo's stamps.
    p.date[0] = 'X';
    p.gps = {1, 2, true};
    if (!airpaper::decode(input, &limit, p)) return 1;
    if (std::ferror(stdin) || !std::feof(stdin)) return 2;
    std::printf("%d %d %d %d %s ", p.x, p.y, p.w, p.h, p.date);
    if (p.gps.valid) std::printf("%.8f,%.8f", p.gps.latitude, p.gps.longitude);
    std::putchar('\n');
    return std::fwrite(p.rgb, 1, storage.size(), stdout) == storage.size() ? 0 : 3;
}
