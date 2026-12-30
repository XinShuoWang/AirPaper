// Replay HTTP envelopes through the code actually patched into ESP32Drop.
// No sockets or IDE required. Each negative case checks that finish didn't
// publish and that an admitted upload was torn down exactly once.
#include "ad_airpaper.h"
#include "ad_serve.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <string>
#include <vector>
#include <zlib.h>

using Bytes = std::vector<uint8_t>;

struct Source {
    Bytes body;
    size_t part;
    size_t pos = 0;
    int terminal = -1;
};

static int readPart(HttpRdr *r, unsigned char *dst, int want) {
    auto &src = *static_cast<Source *>(r->ctx);
    const size_t n = std::min({size_t(want), src.part, src.body.size() - src.pos});
    if (!n) return src.terminal;
    memcpy(dst, src.body.data() + src.pos, n);
    src.pos += n;
    return int(n);
}

static struct {
    Bytes bytes;
    bool allow = true, canFeed = true, canFinish = true;
    int opened = 0, aborted = 0, finished = 0;
} state;

extern "C" bool airpaper_available() { return state.allow; }
extern "C" bool airpaper_open() { ++state.opened; return state.allow; }
extern "C" bool airpaper_feed(const uint8_t *data, size_t size) {
    if (!state.canFeed) return false;
    state.bytes.insert(state.bytes.end(), data, data + size);
    return true;
}
extern "C" bool airpaper_finish() { ++state.finished; return state.canFinish; }
extern "C" void airpaper_abort() { ++state.aborted; }

static Bytes compressData(const Bytes &input, bool gzip = false) {
    z_stream z{};
    assert(deflateInit2(&z, 6, Z_DEFLATED, gzip ? 31 : 15, 8, Z_DEFAULT_STRATEGY) == Z_OK);
    Bytes output(deflateBound(&z, input.size()));
    z.next_in = const_cast<uint8_t *>(input.data());
    z.avail_in = input.size();
    z.next_out = output.data();
    z.avail_out = output.size();
    assert(deflate(&z, Z_FINISH) == Z_STREAM_END);
    output.resize(z.total_out);
    assert(deflateEnd(&z) == Z_OK);
    return output;
}

static Bytes record(const Bytes &input, bool stored = false) {
    const Bytes data = stored ? input : compressData(input);
    const uint32_t word = (stored ? AD_DVZIP_FLAG : 0) | data.size();
    Bytes out;
    for (int s = 24; s >= 0; s -= 8) out.push_back(uint8_t(word >> s));
    out.insert(out.end(), data.begin(), data.end());
    return out;
}

static Bytes httpChunks(const Bytes &body, size_t size) {
    Bytes result;
    for (size_t i = 0; i < body.size(); i += size) {
        const size_t n = std::min(size, body.size() - i);
        char hex[20];
        int l = snprintf(hex, sizeof(hex), "%zx\r\n", n);
        result.insert(result.end(), hex, hex + l);
        result.insert(result.end(), body.begin() + i, body.begin() + i + n);
        result.insert(result.end(), {'\r','\n'});
    }
    result.insert(result.end(), {'0','\r','\n','\r','\n'});
    return result;
}

static int cases;
static void run(Source src, bool chunked, const Bytes *expected, uint32_t cap = 36u << 20,
                int length = -1, bool allow = true, bool feed = true, bool finish = true) {
    ++cases;
    state = {};
    state.allow = allow;
    state.canFeed = feed;
    state.canFinish = finish;
    HttpRdr r;
    http_rdr_init(&r, &src, readPart);
    airpaper_port::Scratch work{};
    airpaper_port::Upload upload(r, work, cap, nullptr);
    const char *status = upload.receive(chunked, length < 0 ? int(src.body.size()) : length);
    assert(state.opened == 1);
    if (expected) {
        assert(!strcmp(status, "200 OK"));
        assert(state.finished == 1 && !state.aborted);
        assert(state.bytes == *expected);
    } else {
        assert(strcmp(status, "200 OK"));
        assert(state.aborted == int(allow));
        assert(state.finished == int(!finish && feed && allow));
    }
}

static void dispatch(std::string path, std::string headers, bool allow, bool shouldRead) {
    ++cases;
    auto req = "POST /" + path + " HTTP/1.1\r\n" + headers + "\r\n";
    Source src{Bytes(req.begin(), req.end()), 3};
    HttpRdr r;
    http_rdr_init(&r, &src, readPart);
    struct Capture { std::string reply; int calls = 0; } capture;
    HttpServe sv{};
    sv.io = &capture;
    sv.r = &r;
    sv.now = [](HttpServe *) { return uint32_t(0); };
    sv.set_timeout = [](HttpRdr *, uint32_t) {};
    sv.log = [](HttpServe *, const char *) {};
    sv.write = [](HttpServe *s, const unsigned char *bytes, int n) {
        static_cast<Capture *>(s->io)->reply.append(reinterpret_cast<const char *>(bytes), n);
        return n;
    };
    sv.upload = [](HttpServe *s, bool, int) { ++static_cast<Capture *>(s->io)->calls; };
    sv.available = [](HttpServe *) { return airpaper_available(); };
    uint32_t counters[5]{};
    sv.disc_ms = &counters[0]; sv.ask_ms = &counters[1];
    sv.disc_ok = &counters[2]; sv.ask_ok = &counters[3]; sv.desync = &counters[4];
    state.allow = allow;
    serve_http_run(&sv);
    assert(capture.calls == int(shouldRead));
    if (!allow) assert(capture.reply.find("HTTP/1.1 403 Forbidden") == 0);
}

int main() {
    Bytes raw = {'0','7','0','7','0','7'};
    for (size_t i = 0; i < 131072; ++i) raw.push_back(uint8_t(i * i + i / 991));
    const Bytes compressed = record(raw);
    const Bytes literal = record(raw, true);
    const Bytes gz = compressData(raw, true);
    for (const auto &wire : {raw, compressed, literal, gz}) {
        run({wire, 1}, false, &raw);
        run({httpChunks(wire, 1), 19}, true, &raw);
        run({httpChunks(wire, 8191), 3}, true, &raw);
        run({wire, 2048}, false, nullptr, raw.size() - 1);
        run({wire, 64}, false, nullptr, 36u << 20, int(wire.size() + 1));
    }

    // Mixed 9 MiB wire, one HTTP chunk, many DvZip records. An explicit
    // terminator is optional but cannot be followed by further body data.
    Bytes big = compressed, expected = raw;
    for (int i = 0; i < 72; ++i) {
        big.insert(big.end(), literal.begin(), literal.end());
        expected.insert(expected.end(), raw.begin(), raw.end());
    }
    big.insert(big.end(), 4, 0);
    run({httpChunks(big, big.size()), 2048}, true, &expected);
    big.push_back(1);
    run({big, 256}, false, nullptr);

    auto corruptZlib = compressed, corruptGzip = gz;
    corruptZlib.back() ^= 4;
    corruptGzip[gz.size() - 8] ^= 1;
    run({corruptZlib, 2}, false, nullptr);
    run({corruptGzip, 33}, false, nullptr);
    corruptGzip = gz;
    corruptGzip.back() ^= 1;
    run({corruptGzip, 4096}, false, nullptr);

    for (const Bytes &wire : {compressed, literal, gz}) {
        run({Bytes(wire.begin(), wire.end() - 1), 37}, false, nullptr);
        auto missing = httpChunks(wire, 203);
        missing.resize(missing.size() - 5);
        run({missing, 5, 0, 0}, true, nullptr); // timeout, no last-chunk
        missing.push_back('x');
        run({missing, 5}, true, nullptr);
    }
    run({{'F','F','F','F','F','F','F','F','\r','\n'}, 1}, true, nullptr);
    run({{'0','\r','\n','\r','\n'}, 1}, true, nullptr);
    run({compressed, 9}, false, nullptr, 36u << 20, -1, false);
    run({compressed, 9}, false, nullptr, 36u << 20, -1, true, false);
    run({compressed, 9}, false, nullptr, 36u << 20, -1, true, true, false);
    run({compressed, 9}, false, &raw);
    for (const auto *path : {"Discover", "Ask", "Upload"})
        dispatch(path, "Expect: 100-continue\r\n", false, false);
    dispatch("Upload", "Content-Length: 42\r\n", true, true);
    dispatch("Upload", "Transfer-Encoding: chunked\r\n", true, true);
    dispatch("Upload", "Content-Length: 4294967297\r\n", true, false);
    dispatch("Upload", "Content-Length: 10\r\nContent-Length: 12\r\n", true, false);
    dispatch("Upload", "Content-Length: 20\r\nTransfer-Encoding: chunked\r\n", true, false);
    printf("ESP32Drop: %d transport and admission checks passed (host zlib)\n", cases);
}
