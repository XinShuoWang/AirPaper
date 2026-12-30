#include "hooks.h"
#include <utility>

namespace {
std::atomic<airpaper::Receiver *> device{nullptr};
std::atomic<unsigned> rejected{0};
std::atomic<const char *> lastFormat{"unknown"};
airpaper::Receiver *active = nullptr; // accessed only by TLS task
}

void airpaper::bind(Receiver &receiver) { device.store(&receiver, std::memory_order_release); }
unsigned airpaper::failures() { return rejected.load(); }

const char *airpaper::lastRejectedFormat() { return lastFormat.load(); }

bool airpaper_available() {
    auto *rx = device.load(std::memory_order_acquire);
    return rx && rx->available();
}
bool airpaper_open() {
    auto *rx = device.load(std::memory_order_acquire);
    if (active || !rx || !rx->open()) return false;
    active = rx;
    return true;
}
bool airpaper_feed(const uint8_t *data, size_t n) {
    return active && active->feed(data, n);
}
bool airpaper_finish() {
    auto *rx = std::exchange(active, nullptr);
    if (!rx) return false;
    if (rx->finish()) return true;
    lastFormat = rx->format();
    ++rejected;
    return false;
}
void airpaper_abort() {
    auto *rx = std::exchange(active, nullptr);
    if (!rx) return;
    rx->abort();
    lastFormat = rx->format();
    ++rejected;
}
