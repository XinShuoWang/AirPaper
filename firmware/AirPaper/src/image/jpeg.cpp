#include "jpeg.h"
#include "../core/limits.h"
#include "../tjpgd/tjpgd.h"

#include <cstdlib>
#include <cstring>
#include <memory>
#if defined(ARDUINO_ARCH_ESP32) || defined(ESP_PLATFORM)
#include <esp_heap_caps.h>
#endif

namespace airpaper {
namespace {

constexpr size_t PoolSize = 8192;

using Buffer = std::unique_ptr<uint8_t, decltype(&std::free)>;

Buffer allocate(size_t size) {
#if defined(ARDUINO_ARCH_ESP32) || defined(ESP_PLATFORM)
    void *p = heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
#else
    void *p = std::malloc(size);
#endif
    return Buffer(static_cast<uint8_t *>(p), std::free);
}

bool dateValid(const uint8_t *s) {
    // EXIF DateTimeOriginal is exactly "YYYY:MM:DD HH:MM:SS\0".
    for (int i = 0; i < 20; ++i) {
        if (i == 4 || i == 7 || i == 13 || i == 16) {
            if (s[i] != ':') return false;
        } else if (i == 10 || i == 19) {
            if (s[i] != (i == 10 ? ' ' : 0)) return false;
        } else if (s[i] < '0' || s[i] > '9') {
            return false;
        }
    }
    auto pair = [s](int i) { return (s[i] - '0') * 10 + s[i + 1] - '0'; };
    int year = pair(0) * 100 + pair(2), month = pair(5), day = pair(8);
    if (!year || month < 1 || month > 12 || day < 1) return false;
    const int days[] = {31,28,31,30,31,30,31,31,30,31,30,31};
    bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    return day <= days[month - 1] + (month == 2 && leap) &&
           pair(11) < 24 && pair(14) < 60 && pair(17) < 60;
}

// Offsets are relative to the TIFF header, never to the JPEG or the APP1 header.
// Only follow the Exif and GPS directories referenced by IFD0, never thumbnails.
struct Exif {
    const uint8_t *base;
    size_t size;
    bool little;

    uint16_t u16(const uint8_t *p) const {
        return little ? p[0] | (p[1] << 8) : (p[0] << 8) | p[1];
    }

    uint32_t u32(const uint8_t *p) const {
        uint32_t a = u16(p), b = u16(p + 2);
        return little ? a | (b << 16) : (a << 16) | b;
    }

    const uint8_t *entry(uint32_t offset, int tag, int type, uint32_t count) const {
        if (offset < 8 || offset > size || size - offset < 2) return nullptr;
        const uint8_t *p = base + offset;
        size_t n = u16(p);
        if (n > (size - offset - 2) / 12) return nullptr;
        p += 2;
        for (size_t i = 0; i < n; ++i, p += 12) {
            if (u16(p) == tag && u16(p + 2) == type && u32(p + 4) == count)
                return p + 8;
        }
        return nullptr;
    }

    bool coordinate(uint32_t ifd, bool latitude, double &value) const {
        // GPSLatitudeRef/LongitudeRef are inline ASCII. The next tag points
        // to three unsigned TIFF rationals for degrees, minutes and seconds.
        int tag = latitude ? 1 : 3;
        auto ref = entry(ifd, tag, 2, 2);
        auto data = entry(ifd, tag + 1, 5, 3);
        if (!ref || ref[1] || !data) return false;
        bool negative = ref[0] == (latitude ? 'S' : 'W');
        if (!negative && ref[0] != (latitude ? 'N' : 'E')) return false;
        uint32_t offset = u32(data);
        if (offset < 8 || offset > size || size - offset < 24) return false;
        double dms[3];
        for (int i = 0; i < 3; ++i) {
            const uint8_t *r = base + offset + i * 8;
            uint32_t denominator = u32(r + 4);
            if (!denominator) return false;
            dms[i] = double(u32(r)) / denominator;
        }
        if (dms[1] >= 60 || dms[2] >= 60) return false;
        double degrees = dms[0] + dms[1] / 60 + dms[2] / 3600;
        if (degrees > (latitude ? 90 : 180)) return false;
        value = negative ? -degrees : degrees;
        return true;
    }

    void extract(int &orientation, Photo &photo) const {
        if (size < 8 || base[0] != base[1] || (base[0] != 'I' && base[0] != 'M')
            || u16(base + 2) != 42) return;
        uint32_t ifd = u32(base + 4);
        if (auto p = entry(ifd, 0x0112, 3, 1)) {
            int value = u16(p);
            if (value >= 1 && value <= 8) orientation = value;
        }
        if (auto gps = entry(ifd, 0x8825, 4, 1)) {
            double lat, lon;
            if (coordinate(u32(gps), true, lat) && coordinate(u32(gps), false, lon))
                photo.gps = {lat, lon, true};
        }
        auto exif = entry(ifd, 0x8769, 4, 1);
        auto value = entry(exif ? u32(exif) : ifd, 0x9003, 2, 20);
        if (!value) return;
        uint32_t offset = u32(value);
        if (offset > size || size - offset < 20 || !dateValid(base + offset)) return;
        std::memcpy(photo.date, base + offset, 10);
        photo.date[4] = photo.date[7] = '.';
        photo.date[10] = '\0';
    }
};

struct Decoder {
    Read read;
    void *context;
    Photo &photo;
    int orientation = 1;
    int sourceW = 0, sourceH = 0; // After TJpgDec scaling, before rotation.
    int targetW = 0, targetH = 0;

    // Short reads are normal at transport boundaries. Only zero is EOF.
    size_t fill(uint8_t *dst, size_t n) {
        size_t done = 0;
        while (done < n) {
            size_t chunk = n - done > JD_SZBUF ? JD_SZBUF : n - done;
            size_t got = read(context, dst + done, chunk);
            if (!got || got > chunk) break;
            done += got;
        }
        return done;
    }

    size_t skip(uint8_t marker, uint8_t *scratch, size_t size) {
        size_t left = size;
        if (marker == 0xE1 && left >= 14) {
            if (fill(scratch, 6) != 6) return 0;
            left -= 6;
            if (!std::memcmp(scratch, "Exif\0\0", 6)) {
                // APP1 carries a 16-bit segment length, so this cannot exceed 65527.
                auto data = allocate(left);
                if (!data || fill(data.get(), left) != left) return 0;
                Exif{data.get(), left, data.get()[0] == 'I'}.extract(orientation, photo);
                return size;
            }
        }
        while (left) {
            size_t take = left > JD_SZBUF ? JD_SZBUF : left;
            if (fill(scratch, take) != take) return 0;
            left -= take;
        }
        return size;
    }

    static size_t input(JDEC *jd, uint8_t *dst, size_t n) {
        auto &d = *static_cast<Decoder *>(jd->device);
        return dst ? d.fill(dst, n) : d.skip(jd->skip_marker, jd->inbuf, n);
    }

    int layout(int w, int h) {
        bool swap = orientation >= 5;
        int ow = swap ? h : w, oh = swap ? w : h;
        if (ow * CanvasHeight > oh * CanvasWidth) {
            photo.w = CanvasWidth;
            photo.h = (oh * CanvasWidth + ow / 2) / ow;
            if (photo.h < 1) photo.h = 1;
        } else {
            photo.h = CanvasHeight;
            photo.w = (ow * CanvasHeight + oh / 2) / oh;
            if (photo.w < 1) photo.w = 1;
        }
        photo.x = (CanvasWidth - photo.w) / 2;
        photo.y = (CanvasHeight - photo.h) / 2;
        targetW = swap ? photo.h : photo.w;
        targetH = swap ? photo.w : photo.h;

        // Use the largest available box filter that leaves at least the
        // required number of pixels on each axis (3024x4032 -> 756x1008).
        int scale = 0;
        while (scale < 3 && w / 2 >= targetW && h / 2 >= targetH) {
            w /= 2;
            h /= 2;
            ++scale;
        }
        sourceW = w;
        sourceH = h;
        return scale;
    }

    // First destination pixel whose centre samples source coordinate >= pos.
    static int start(int pos, int source, int target) {
        return (2 * pos * target + source - 1) / (2 * source);
    }

    static int output(JDEC *jd, void *pixels, JRECT *rect) {
        auto &d = *static_cast<Decoder *>(jd->device);
        const auto &p = d.photo;
        int l = start(rect->left, d.sourceW, d.targetW);
        int r = start(rect->right + 1, d.sourceW, d.targetW);
        int t = start(rect->top, d.sourceH, d.targetH);
        int b = start(rect->bottom + 1, d.sourceH, d.targetH);
        int stride = rect->right + 1 - rect->left;
        bool swap = d.orientation >= 5;
        bool flipX = d.orientation == 2 || d.orientation == 3 ||
                     d.orientation == 6 || d.orientation == 7;
        bool flipY = d.orientation == 3 || d.orientation == 4 ||
                     d.orientation == 7 || d.orientation == 8;
        for (int y = t; y < b; ++y) {
            int sy = ((2 * y + 1) * d.sourceH) / (2 * d.targetH) - rect->top;
            for (int x = l; x < r; ++x) {
                int sx = ((2 * x + 1) * d.sourceW) / (2 * d.targetW) - rect->left;
                int dx = swap ? y : x, dy = swap ? x : y;
                if (flipX) dx = p.w - 1 - dx;
                if (flipY) dy = p.h - 1 - dy;
                auto dst = p.rgb + ((p.y + dy) * CanvasWidth + p.x + dx) * 3;
                auto src = static_cast<const uint8_t *>(pixels) + (sy * stride + sx) * 3;
                std::memcpy(dst, src, 3);
            }
        }
        return 1;
    }

    bool finish(JDEC &jd) {
        // TJpgDec stops after the last MCU. In non-lookahead mode dptr
        // points to its last byte and dctr reports the unread suffix.
        auto next = [&]() -> int {
            if (jd.dctr) {
                --jd.dctr;
                return *++jd.dptr;
            }
            uint8_t byte;
            return fill(&byte, 1) == 1 ? byte : -1;
        };
        if (next() != 0xFF) return false;
        int marker;
        do { marker = next(); } while (marker == 0xFF);
        return marker == 0xD9 && next() == -1;
    }
};

} // namespace

bool decode(Read read, void *context, Photo &photo) {
    if (!read || !photo.rgb) return false;
    photo.date[0] = '\0';
    photo.gps = {};
    auto pool = allocate(PoolSize);
    if (!pool) return false;
    Decoder decoder{read, context, photo};
    JDEC jd;
    if (jd_prepare(&jd, Decoder::input, pool.get(), PoolSize, &decoder) != JDR_OK)
        return false;
    if (jd.width > MaxEdge || jd.height > MaxEdge ||
        uint32_t(jd.width) * jd.height > MaxPixels) return false;
    photo.orientation = decoder.orientation;
    photo.originalWidth = jd.width;
    photo.originalHeight = jd.height;
    int scale = decoder.layout(jd.width, jd.height);
    std::memset(photo.rgb, 0xFF, PhotoSize);
    return jd_decomp(&jd, Decoder::output, scale) == JDR_OK && decoder.finish(jd);
}

} // namespace airpaper
