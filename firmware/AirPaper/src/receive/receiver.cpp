#include "receiver.h"
#include "../image/jpeg.h"
#include <algorithm>
#include <chrono>
#include <cstring>
#ifdef ARDUINO_ARCH_ESP32
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#endif

namespace airpaper {
bool Receiver::available() const {
    return state_.load() == State::Idle && now_() < WindowMs;
}

bool Receiver::open() {
    if (state_.load() != State::Idle) return false;
    const auto t = now_();
    if (t >= WindowMs) return false;
    started_ = t;
    prefixBytes_ = head_ = used_ = peak_ = 0;
    eof_ = cancelled_ = false;
    photo_ = {memory_.rgb, 0, 0, 0, 0, {}};
    archive_.reset(write, this);
    state_.store(State::Queued);
    return true;
}

// Diagnostics only. The decoder, not the name or this signature, admits a file.
const char *Receiver::format() const {
    if (prefixBytes_ >= 2 && prefix_[0] == 0xff && prefix_[1] == 0xd8) return "JPEG";
    if (prefixBytes_ >= 4 && !std::memcmp(prefix_, "\x89PNG", 4)) return "PNG";
    if (prefixBytes_ >= 8 && !std::memcmp(prefix_ + 4, "ftyp", 4)) return "ISO-BMFF";
    return "unknown";
}

bool Receiver::write(void *self, const uint8_t *p, size_t n) {
    auto &r = *static_cast<Receiver *>(self);
    std::unique_lock<std::mutex> lock(r.mutex_);
    if (r.prefixBytes_ < sizeof(r.prefix_)) {
        size_t size = std::min(n, sizeof(r.prefix_) - r.prefixBytes_);
        std::memcpy(r.prefix_ + r.prefixBytes_, p, size);
        r.prefixBytes_ += size;
    }
    while (n) {
        if (r.cancelled_ || r.elapsed() >= TransferMs) return false;
        if (r.used_ == RingSize) {
            r.changed_.wait_for(lock, std::chrono::milliseconds(250));
            continue;
        }
        const size_t tail = (r.head_ + r.used_) % RingSize;
        const size_t chunk = std::min({n, RingSize - tail, RingSize - r.used_});
        std::memcpy(r.memory_.ring.bytes + tail, p, chunk);
        n -= chunk;
        p += chunk;
        r.used_ += chunk;
        r.peak_ = std::max(r.peak_, r.used_);
        r.changed_.notify_one();
    }
    return true;
}

size_t Receiver::read(void *self, uint8_t *out, size_t n) {
    auto &r = *static_cast<Receiver *>(self);
    std::unique_lock<std::mutex> lock(r.mutex_);
    while (!r.used_ && !r.cancelled_ && !r.eof_ && r.elapsed() < TransferMs)
        r.changed_.wait_for(lock, std::chrono::milliseconds(250));
    if (r.cancelled_ || r.elapsed() >= TransferMs || !r.used_) return 0;
    const size_t take = std::min({n, r.used_, RingSize - r.head_});
    std::memcpy(out, r.memory_.ring.bytes + r.head_, take);
    r.head_ = (r.head_ + take) % RingSize;
    r.used_ -= take;
    lock.unlock();
    r.changed_.notify_one();
#ifdef ARDUINO_ARCH_ESP32
    if (r.head_ % 8192 < take) vTaskDelay(1); // let idle run even on sustained backpressure
#endif
    return take;
}

bool Receiver::feed(const uint8_t *data, size_t n) {
    auto state = state_.load();
    return (state == State::Queued || state == State::Decoding) &&
           elapsed() < TransferMs && archive_.feed(data, n);
}

// The producer owns the archive. The consumer owns the Photo until it signals
// Decoded. Both sides must finish before buffers may be reused, even on abort.
bool Receiver::stop(bool valid) {
    std::unique_lock<std::mutex> lock(mutex_);
    if (state_ == State::Idle || state_ == State::Ready || state_ == State::Spent)
        return false;
    cancelled_ |= !valid;
    eof_ = true;
    if (cancelled_ && state_ == State::Queued) {
        state_ = State::Idle;
        return false;
    }
    changed_.notify_one();
    changed_.wait(lock, [this] { return state_ == State::Decoded; });
    const bool ok = !cancelled_ && elapsed() < TransferMs;
    state_ = ok ? State::Ready : State::Idle;
    return ok;
}

void Receiver::abort() { stop(false); }

bool Receiver::finish() {
    return stop(archive_.finish() && elapsed() < TransferMs);
}

const Photo *Receiver::poll() {
    if (state_ == State::Ready) {
        state_ = State::Spent;
        return &photo_;
    }
    if (state_ != State::Queued) return nullptr;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (state_ != State::Queued) return nullptr;
        state_ = State::Decoding;
    }
    const bool good = decode(read, this, photo_);
    {
        std::lock_guard<std::mutex> lock(mutex_);
        cancelled_ |= !good || !eof_ || used_ != 0;
        state_ = State::Decoded;
    }
    changed_.notify_one();
    return nullptr;
}
} // namespace airpaper
