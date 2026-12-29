#pragma once
#include "archive.h"
#include "types.h"
#include <atomic>
#include <condition_variable>
#include <mutex>

namespace airpaper {
constexpr size_t RingSize = 64 * 1024;
constexpr uint64_t WindowMs = 600000;
constexpr uint64_t TransferMs = 30 * 60 * 1000;
using ClockMs = uint64_t (*)();

// Allocated once in PSRAM. The decoder and renderer never need to run together.
struct Storage {
    alignas(float) uint8_t ring[RingSize];
    uint8_t rgb[PhotoSize];
    uint8_t frame[FrameSize];
};
static_assert(sizeof(Storage) == 984832, "recheck memory budget");

class Receiver {
public:
    // now() is monotonic milliseconds from boot. Arrival at exactly 10 min is late.
    Receiver(Storage &memory, ClockMs now) : memory_(memory), now_(now) {}
    bool available() const;

    // Single producer (the ESP32Drop TLS listener), always in this order.
    bool open();
    bool feed(const uint8_t *data, size_t n);
    bool finish();
    void abort();

    // Single consumer (Arduino loop). Returns one validated frame candidate at
    // most once per boot. While receiving, waits for input, EOF or cancellation.
    const Photo *poll();

    // Sample only from the producer after finish/abort, or after successful poll.
    const char *format() const;
    size_t peak() const { return peak_; }
    size_t bytes() const { return archive_.photoBytes(); }
    uint64_t elapsed() const { return now_() - started_; }
private:
    enum class State { Idle, Queued, Decoding, Decoded, Ready, Spent };
    static size_t read(void *self, uint8_t *out, size_t n);
    static bool write(void *self, const uint8_t *p, size_t n);
    bool stop(bool valid);

    uint8_t prefix_[12]{};
    size_t prefixBytes_ = 0;
    Storage &memory_;
    ClockMs now_;
    Archive archive_;
    Photo photo_{};
    std::atomic<State> state_{State::Idle};
    uint64_t started_ = 0;
    std::mutex mutex_;
    std::condition_variable changed_;
    size_t head_ = 0, used_ = 0, peak_ = 0;
    bool cancelled_ = false, eof_ = false;
};
} // namespace airpaper
