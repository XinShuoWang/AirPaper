// Real sender framing -> HTTP body -> cpio -> bounded two-task pipe ->
// baseline JPEG -> render -> recorded physical panel transactions.
#include "fake_panel.h"
#include "receive/hooks.h"
#include "image/render.h"
#include "ad_airpaper.h"
#include "ad_pack.h"
#include "ad_zlib.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstring>
#include <fstream>
#include <iterator>
#include <thread>

static Storage memory;
static std::atomic<uint64_t> clockMs{0};
static uint64_t now() { return clockMs.load(); }
static airpaper_port::Scratch scratch;

static Bytes load(const char *path) {
    std::ifstream in(path, std::ios::binary);
    assert(in);
    return Bytes(std::istreambuf_iterator<char>(in), {});
}

static Bytes pack(const Bytes &image, bool duplicate = false) {
    const uint8_t sidecar[] = {0, 5, 0x16, 7, 1, 2, 3, 4};
    AdPackFile files[] = {
        {"._photo", sidecar, sizeof(sidecar), 0},
        {"photo.heic", image.data(), uint32_t(image.size()), 0},
        {"second.jpg", image.data(), uint32_t(image.size()), 0}
    };
    const int n = duplicate ? 3 : 2;
    Bytes raw(ad_pack_bound(files, n));
    assert(ad_pack_cpio(raw.data(), raw.size(), files, n) == raw.size());
    return raw;
}

static Bytes dvzip(const Bytes &raw) {
    constexpr uint32_t grain = 128 * 1024;
    Bytes body(adz_dvzip_body_bound(raw.size(), grain));
    assert(adz_dvzip_body(body.data(), body.size(), raw.data(), raw.size(), grain) == body.size());
    return body;
}

struct Source {
    const Bytes &body;
    size_t piece, offset = 0;
    uint64_t advanceTo;
    bool timeout;
};

static int readPart(HttpRdr *r, unsigned char *dst, int want) {
    auto &s = *static_cast<Source *>(r->ctx);
    if (s.advanceTo) clockMs.store(s.advanceTo);
    size_t n = std::min({s.body.size() - s.offset, size_t(want), s.piece});
    if (!n) return s.timeout ? 0 : -1;
    memcpy(dst, s.body.data() + s.offset, n);
    s.offset += n;
    return int(n);
}

static bool send(Receiver &rx, Recorder &panel, const Bytes &data, size_t piece,
                 uint64_t advance = 0, bool timeout = false, bool slowWorker = false) {
    Source source{data, piece, 0, advance, timeout};
    std::atomic<bool> done{false};
    bool success = false;
    int before = panel.starts;
    std::thread tls([&] {
        HttpRdr reader;
        http_rdr_init(&reader, &source, readPart);
        airpaper_port::Upload upload(reader, scratch, Archive::MaxArchive, nullptr);
        success = !strcmp(upload.receive(false, int(data.size()) + int(timeout)), "200 OK");
        done.store(true);
    });
    if (slowWorker) std::this_thread::sleep_for(std::chrono::milliseconds(20));
    auto worker = [&] {
        if (auto *photo = rx.poll()) {
            render(*photo, memory.frame, memory.ring);
            assert(showPanel(memory.frame, panel));
        }
    };
    while (!done.load()) {
        worker();
        std::this_thread::yield();
    }
    tls.join();
    worker();
    worker();
    assert(panel.starts == before + int(success));
    assert(panel.starts <= 1);
    return success;
}

static int ink(int x, int y) {
    return (memory.frame[y * 240 + x / 2] >> ((x & 1) ? 0 : 4)) & 15;
}

static void border(int left, int top, int w, int h, bool hasDate) {
    int x1 = 480, x2 = -1, y1 = 720, y2 = -1;
    for (int y = 0; y < PanelHeight; ++y) for (int x = 0; x < PanelWidth; ++x) {
        if (x >= left && y >= top && x < left+w && y < top+h) continue;
        if (ink(x, y) == 1) continue;
        assert(hasDate && ink(x, y) == 0);
        x1 = std::min(x1, x); y1 = std::min(y1, y);
        x2 = std::max(x2, x); y2 = std::max(y2, y);
    }
    if (hasDate) assert(x1+x2 == 479 && y1+y2 == 1319 && y2-y1 == 17);
}

int main(int argc, char **argv) {
    assert(argc == 4);
    const auto sample = load(argv[1]);
    const auto good = dvzip(pack(sample));
    const auto large = load(argv[2]);
    assert(large.size() > 8u*1024*1024);
    Receiver rx(memory, now);
    airpaper::bind(rx);
    Recorder bus;
    assert(!rx.poll() && airpaper_available());
    // No reader yet. Cancellation must not wait on a never-started worker.
    assert(airpaper_open() && !airpaper_open());
    airpaper_abort();
    airpaper_abort();
    assert(airpaper_available());

    for (auto bytes : {Bytes{0x89,'P','N','G'}, Bytes{0,0,0,12,'f','t','y','p','h','e','i','c'},
                       Bytes(sample.begin(), sample.end() - 2), load(argv[3])}) {
        assert(!send(rx, bus, dvzip(pack(bytes)), 19));
        const char *expected = bytes[0] == 0x89 ? "PNG" : bytes[0] == 0 ? "ISO-BMFF" : "JPEG";
        assert(!std::strcmp(airpaper::lastRejectedFormat(), expected));
        assert(airpaper_available());
    }
    auto partial = pack(sample);
    partial.pop_back();
    assert(!send(rx, bus, dvzip(partial), 91));
    assert(!send(rx, bus, dvzip(pack(sample, true)), 1));
    Bytes corrupt = good;
    corrupt[corrupt.size()-5] ^= 1; // final Adler checksum
    assert(!send(rx, bus, corrupt, 23));
    assert(!send(rx, bus, good, 57, 0, true));
    assert(!bus.starts && airpaper_available());

    // Empty ring, full ring, and a broken final record after >8 MiB.
    const auto huge = dvzip(pack(large));
    for (size_t end : {size_t(250), size_t(90000), huge.size() - 1}) {
        Bytes interrupted(huge.begin(), huge.begin() + end);
        assert(!send(rx, bus, interrupted, 2048, 0, true, true));
        assert(!bus.starts && airpaper_available());
    }

    clockMs = 599000;
    assert(send(rx, bus, good, 1, 601000));
    border(24, 150, 432, 324, true);
    assert(ink(35, 165) == 3 && ink(440, 165) == 6);
    assert(!send(rx, bus, good, 1024));
    assert(!airpaper_available() && bus.starts == 1);

    clockMs = 600000;
    Receiver expired(memory, now);
    airpaper::bind(expired);
    assert(!airpaper_available() && !airpaper_open() && !expired.poll());
    clockMs = 599999;
    Receiver lateFailure(memory, now);
    airpaper::bind(lateFailure);
    assert(!send(lateFailure, bus, corrupt, 11, 600001));
    assert(!airpaper_available());

    clockMs = 0;
    Receiver timed(memory, now);
    airpaper::bind(timed);
    assert(!send(timed, bus, good, 100, TransferMs));

    clockMs = 0;
    Recorder largeBus;
    Receiver reboot(memory, now);
    airpaper::bind(reboot);
    assert(send(reboot, largeBus, huge, 1031, 0, false, true));
    assert(reboot.peak() <= RingSize && reboot.bytes() == large.size());
    assert(!airpaper_available() && !airpaper_open()); // still inside the window
    border(24, 24, 432, 576, false);
    assert(largeBus.wire.size() == FrameSize);
    std::printf("pipeline: JPEG=%zu B, ring peak=%zu B, shared buffers=%zu B, SPI=%zu B\n",
                reboot.bytes(), reboot.peak(), sizeof(memory), largeBus.wire.size());
    std::puts("pipeline: interruptions, retries, 599s/600s, timeout, single update and reboot passed");
}
