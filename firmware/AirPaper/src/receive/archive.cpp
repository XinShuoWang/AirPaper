#include "archive.h"

#include <string.h>

namespace airpaper {
namespace {

int digit(uint8_t c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return 16;
}

// Called only on validated digits. The 11-digit odc size can occupy 33 bits.
uint64_t number(const uint8_t *p, size_t n, int base) {
    uint64_t x = 0;
    while (n--) x = x * base + digit(*p++);
    return x;
}

// Paths are never opened. Accept the sender's "." directory, "./" prefix
// and nested Finder paths, rejecting empty or parent components.
bool safePath(const char *p, bool dir) {
    if (dir && (!strcmp(p, ".") || !strcmp(p, "./"))) return true;
    if (strncmp(p, "./", 2) == 0) p += 2;
    for (;;) {
        const char *start = p;
        for (; *p && *p != '/'; ++p) {
            if (uint8_t(*p) < 32 || *p == 127 || *p == '\\' || *p == ':') return false;
        }
        if (p == start || (p - start == 1 && *start == '.') ||
            (p - start == 2 && start[0] == '.' && start[1] == '.')) return false;
        if (!*p) return true;
        ++p;
        if (!*p) return dir;
    }
}

} // namespace

void Archive::reset(Write write, void *context) {
    write_ = write;
    context_ = context;
    total_ = sent_ = used_ = padding_ = 0;
    format_ = 0;
    need_ = 6;
    phase_ = Phase::Header;
}

bool Archive::header() {
    if (need_ == 6) {
        if (memcmp(buf_, "07070", 5) != 0) return false;
        const char f = char(buf_[5]);
        if ((f != '7' && f != '1' && f != '2') || (format_ && format_ != f)) return false;
        format_ = f;
        need_ = f == '7' ? 76 : 110;
        return true; // retain these six bytes and accumulate the remaining fields
    }

    const bool odc = format_ == '7';
    for (size_t i = 6; i < need_; ++i) {
        if (digit(buf_[i]) >= (odc ? 8 : 16)) return false;
    }
    mode_ = uint32_t(odc ? number(buf_ + 18, 6, 8) : number(buf_ + 14, 8, 16));
    const size_t names = size_t(odc ? number(buf_ + 59, 6, 8) : number(buf_ + 94, 8, 16));
    const uint64_t bytes = odc ? number(buf_ + 65, 11, 8) : number(buf_ + 54, 8, 16);
    expected_ = odc ? 0 : uint32_t(number(buf_ + 102, 8, 16));
    if (names < 2 || names > sizeof(buf_) || bytes > MaxPhoto || mode_ > 0177777u ||
        (format_ != '2' && expected_ != 0)) return false;

    size_ = left_ = size_t(bytes);
    sum_ = 0;
    used_ = 0;
    need_ = names;
    phase_ = Phase::Name;
    return true;
}

bool Archive::name() {
    if (buf_[need_ - 1] || memchr(buf_, 0, need_ - 1)) return false;
    const auto *path = reinterpret_cast<const char *>(buf_);
    if (format_ != '7') padding_ = (4 - (110 + need_) % 4) % 4;
    used_ = 0;

    if (strcmp(path, "TRAILER!!!") == 0) {
        if (size_ || expected_ || mode_ || !sent_) return false;
        phase_ = Phase::Tail;
        return true;
    }
    const bool dir = (mode_ & 0170000u) == 0040000u;
    if (!safePath(path, dir)) return false;
    if (dir) {
        if (size_ || expected_) return false;
        phase_ = Phase::Header;
        need_ = 6;
    } else {
        // Some senders leave mode unspecified. No links or special files.
        if ((mode_ && (mode_ & 0170000u) != 0100000u) || !size_) return false;
        phase_ = Phase::Prefix;
        need_ = size_ < 4 ? size_ : 4;
    }
    return true;
}

bool Archive::payload(const uint8_t *p, size_t n) {
    if (format_ == '2') {
        for (size_t i = 0; i < n; ++i) sum_ += p[i]; // newc crc is the byte sum mod 2^32
    }
    if (!sidecar_) {
        if (!write_(context_, p, n)) return false;
        sent_ += n;
    }
    left_ -= n;
    if (!left_) {
        if (sum_ != expected_) return false;
        if (format_ != '7') padding_ = (4 - size_ % 4) % 4;
        phase_ = Phase::Header;
        need_ = 6;
    }
    return true;
}

bool Archive::feed(const uint8_t *data, size_t size) {
    if (phase_ == Phase::Closed || !write_ || (!data && size) ||
        size > MaxArchive - total_) return fail();
    total_ += size;
    while (size) {
        if (padding_ || phase_ == Phase::Tail) {
            if (*data++ != 0) return fail();
            if (padding_) --padding_;
            --size;
        } else if (phase_ == Phase::Payload) {
            const size_t n = size < left_ ? size : left_;
            if (!payload(data, n)) return fail();
            data += n;
            size -= n;
        } else {
            const size_t n = size < need_ - used_ ? size : need_ - used_;
            memcpy(buf_ + used_, data, n);
            data += n;
            size -= n;
            used_ += n;
            if (used_ != need_) continue;
            if (phase_ == Phase::Header) {
                if (!header()) return fail();
            } else if (phase_ == Phase::Name) {
                if (!name()) return fail();
            } else {
                // Match AppleDouble by magic, never by an untrusted "._" filename.
                sidecar_ = need_ == 4 && memcmp(buf_, "\x00\x05\x16\x07", 4) == 0;
                if (!sidecar_ && sent_) return fail();
                phase_ = Phase::Payload;
                used_ = 0;
                if (!payload(buf_, need_)) return fail();
            }
        }
    }
    return true;
}

bool Archive::finish() {
    const bool ok = phase_ == Phase::Tail && !padding_;
    phase_ = Phase::Closed;
    return ok;
}

} // namespace airpaper
