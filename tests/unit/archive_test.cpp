#include "receive/archive.h"

#include <algorithm>
#include <cassert>
#include <cstdio>
#include <string>

using airpaper::Archive;
using Bytes = std::string;
constexpr unsigned file = 0100644;
constexpr unsigned dir = 0040755;
const Bytes jpeg("\xff\xd8\xff\xe0\0\x30\xff\xd9", 8); // routing test; no image decoder here
const Bytes apple("\0\x05\x16\x07\0\x02\0\0\0", 9);

static Bytes record(Bytes name, Bytes data, unsigned mode = file, char f = '7') {
    char h[111];
    unsigned sum = 0;
    if (f == '2') for (unsigned char c : data) sum += c;
    const auto names = unsigned(name.size() + 1), size = unsigned(data.size());
    if (f == '7') {
        std::snprintf(h, sizeof h, "070707000000000002%06o000765000024000001000000"
                                   "15245051022%06o%011o", mode, names, size);
    } else {
        std::snprintf(h, sizeof h, "07070%c%08x%08x%08x%08x%08x%08x%08x%08x%08x%08x"
                                   "%08x%08x%08x", f, 2, mode, 0, 0, 1, 0, size,
                                   0, 0, 0, 0, names, sum);
    }
    Bytes result = Bytes(h) + name + '\0';
    auto pad = [&] { if (f != '7') while (result.size() % 4) result += '\0'; };
    pad();
    result += data;
    pad();
    return result;
}

static bool collect(void *p, const uint8_t *b, size_t n) {
    assert(n && b);
    static_cast<Bytes *>(p)->append(reinterpret_cast<const char *>(b), n);
    return true;
}

static bool parse(const Bytes &src, Bytes &out, size_t chunk = 17) {
    Archive archive;
    archive.reset(collect, &out);
    for (size_t i = 0; i < src.size(); i += chunk) {
        if (!archive.feed(reinterpret_cast<const uint8_t *>(src.data() + i),
                          std::min(chunk, src.size() - i))) break;
    }
    assert(archive.photoBytes() == out.size());
    return archive.finish();
}

static void reject(const Bytes &src) {
    Bytes out;
    assert(!parse(src, out));
}

int main() {
    static_assert(sizeof(Archive) < 1280, "constant parser workspace");
    Archive a;
    for (const char f : {'7', '1', '2'}) {
        const auto data = jpeg + 'x';
        const auto input = record(".", "", dir, f)
            + record("./NSIRD_Finder_a/._a", apple, file, f)
            + record("./NSIRD_Finder_a/a", data, file, f)
            + record("metadata", apple, file, f)
            + record("TRAILER!!!", "", 0, f);
        const auto *p = reinterpret_cast<const uint8_t *>(input.data());
        for (size_t i = 0; i <= input.size(); ++i) {
            Bytes out;
            a.reset(collect, &out);
            assert(a.feed(p, i));
            assert(a.feed(p + i, input.size() - i));
            assert(a.finish() && out == data && a.photoBytes() == data.size());
            assert(!a.feed(p, 1));
            if (i < input.size()) reject(input.substr(0, i));
        }
        for (size_t step : {1, 2, 5, 76, 110, 512, 4096}) {
            Bytes out;
            assert(parse(input + Bytes(257, 0), out, step) && out == data);
        }
        reject(input + Bytes(1023, 0) + "x");
        reject(input + input);
        auto bad = input;
        bad[11] = 'Z'; // also validate fields ignored by the decoder
        reject(bad);
        if (f != '7') {
            bad = input;
            bad.back() = 1; // nonzero name alignment padding
            reject(bad);
            bad = input;
            bad[102] = '1'; // invalid newc check / crc mismatch for directory
            reject(bad);
        }
        if (f == '2') {
            bad = input;
            bad[bad.find(data) + 1] ^= 1;
            reject(bad);
            bad = input;
            bad[bad.find(apple) + 4] ^= 1;
            reject(bad);
        }
    }

    const auto t = record("TRAILER!!!", "", 0);
    const auto photo = record("./相片.jpg", jpeg);
    const auto ok = photo + t;
    reject("");
    reject(t);
    reject(photo);
    reject(record("._photo", apple) + t);
    reject(photo + record("._fake", jpeg) + t);
    reject(photo + record("empty", "") + t);
    reject(photo + record("TRAILER!!!", "unexpected", 0));
    reject(photo + record("TRAILER!!!junk", "", 0));
    reject(photo + record("TRAILER!!!", "", 0, '1'));
    reject(record("bad-dir", "x", dir) + ok);
    reject(record("symlink", "target", 0120777) + ok);
    for (auto name : {"", ".", "/a", "..", "../a", "./../a", "./foo/../a", "a/", "a//b",
                      "C:/a", "x\\a", "./a\n"}) reject(record(name, jpeg) + t);
    reject(record(Bytes("bad\0name", 8), jpeg) + t);
    reject(record(Bytes(1024, 'n'), jpeg) + t);
    Bytes out;
    assert(parse(record(Bytes(1023, 'n'), jpeg, 0) + t, out) && out == jpeg);
    auto bad = ok;
    bad[76 + Bytes("./相片.jpg").size()] = 'x'; // missing NUL
    reject(bad);
    for (auto field : {"40000000010", "77777777777", "00000000008", "00200000001"}) {
        bad = ok;
        bad.replace(65, 11, field);
        reject(bad);
    }

    const auto *p = reinterpret_cast<const uint8_t *>(ok.data());
    a.reset([](void *, const uint8_t *, size_t) { return false; }, nullptr);
    assert(!a.feed(p, ok.size()) && !a.feed(p, 1) && !a.finish());
    a.reset(collect, &out);
    assert(!a.feed(nullptr, 1));
    a.reset(collect, &out);
    assert(!a.feed(p, SIZE_MAX));

    // Exercise both inclusive limits without allocating the archive.
    const auto accept = [](void *, const uint8_t *, size_t) { return true; };
    auto header = record("a", "");
    header.replace(65, 11, "00200000000"); // 32 MiB in octal
    const uint8_t block[8192] = {};
    for (size_t extra : {0, 1}) {
        a.reset(accept, nullptr);
        assert(a.feed(reinterpret_cast<const uint8_t *>(header.data()), header.size()));
        for (size_t n = 0; n < Archive::MaxPhoto; n += sizeof block) {
            assert(a.feed(block, sizeof block));
        }
        assert(a.photoBytes() == Archive::MaxPhoto);
        assert(a.feed(reinterpret_cast<const uint8_t *>(t.data()), t.size()));
        size_t pad = Archive::MaxArchive - header.size() - Archive::MaxPhoto - t.size();
        while (pad) {
            const auto n = std::min(pad, sizeof block);
            assert(a.feed(block, n));
            pad -= n;
        }
        assert(a.feed(block, extra) == (extra == 0));
        assert(a.finish() == (extra == 0));
    }
    std::printf("archive: all splits, truncations, metadata, limits and malformed inputs passed (%zu B)\n", sizeof a);
}
