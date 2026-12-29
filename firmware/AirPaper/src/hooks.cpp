#include "hooks.h"

namespace {
airpaper::Receiver *device;
std::atomic<unsigned> rejected{0};
std::atomic<const char *> lastFormat{"unknown"};
bool active = false; // accessed only by TLS task
}

void airpaper::bind(Receiver &receiver) { device = &receiver; }
unsigned airpaper::failures() { return rejected.load(); }

const char *airpaper::lastRejectedFormat() { return lastFormat.load(); }

bool airpaper_available() { return device && device->available(); }
bool airpaper_open() {
    if (active || !device || !device->open()) return false;
    active = true;
    return true;
}
bool airpaper_feed(const uint8_t *data, size_t n) {
    return active && device->feed(data, n);
}
bool airpaper_finish() {
    if (!active) return false;
    active = false;
    if (device->finish()) return true;
    lastFormat = device->format();
    ++rejected;
    return false;
}
void airpaper_abort() {
    if (!active) return;
    active = false;
    device->abort();
    lastFormat = device->format();
    ++rejected;
}
