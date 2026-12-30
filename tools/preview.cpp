#include "image/jpeg.h"
#include "core/limits.h"
#include "core/workspace.h"
#include "image/render.h"
#include <cstdio>

static size_t readFile(void *f, uint8_t *buf, size_t size) {
    return std::fread(buf, 1, size, static_cast<FILE *>(f));
}

int main(int argc, char **argv) {
    using namespace airpaper;
    if (argc != 3) {
        std::fprintf(stderr, "Usage: preview image.jpg preview.ppm\n");
        return 2;
    }
    FILE *file = std::fopen(argv[1], "rb");
    if (!file) { std::perror(argv[1]); return 1; }
    static Storage memory;
    Photo photo{memory.rgb, 0, 0, 0, 0, {}};
    const bool ok = decode(readFile, file, photo) && !std::ferror(file) &&
                    std::ftell(file) >= 0 && size_t(std::ftell(file)) <= MaxPhotoBytes;
    std::fclose(file);
    if (!ok) {
        std::fprintf(stderr, "Rejected: need one valid baseline JPEG within limits.\n");
        return 1;
    }
    render(photo, memory.frame, memory.ring);
    FILE *out = std::fopen(argv[2], "wb");
    if (!out) { std::perror(argv[2]); return 1; }
    std::fprintf(out, "P6\n%d %d\n255\n", PanelWidth, PanelHeight);
    for (uint8_t pair : memory.frame) {
        std::fwrite(Palette[pair >> 4], 1, 3, out);
        std::fwrite(Palette[pair & 15], 1, 3, out);
    }
    const bool failed = std::ferror(out);
    if (std::fclose(out) || failed) return 1;
    std::printf("%dx%d at (%d,%d), date=%s gps=%s\n", photo.w, photo.h,
                frameX(photo.x), frameY(photo.y), photo.date[0] ? photo.date : "none",
                photo.gps.valid ? "present" : "none");
}
