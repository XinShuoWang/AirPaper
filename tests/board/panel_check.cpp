// Exercise the manual diagnostic with the real panel sequence and a virtual bus.
#include "../../firmware/AirPaper/AirPaper.ino"
#include "fake_panel.h"
#include <cstdlib>
#include <string>

static std::string input;
static int64_t clockUs;
static bool idleOk, memoryOk;
static int idleCalls, allocations, releases, attempts;
static uint8_t *buffer;
static Recorder recorder;

int TestSerial::available() { return int(input.size()); }
int TestSerial::read() {
    assert(!input.empty());
    int c = static_cast<unsigned char>(input.front());
    input.erase(0, 1);
    return c;
}
int64_t esp_timer_get_time() { return clockUs; }
void delay(unsigned ms) { clockUs += 1000 * int64_t(ms); }

void *heap_caps_malloc(size_t n, unsigned caps) {
    assert(!buffer && n == 172800 && caps == (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    ++allocations;
    if (!memoryOk) return nullptr;
    buffer = static_cast<uint8_t *>(std::malloc(n));
    assert(buffer);
    return buffer;
}
void heap_caps_free(void *p) {
    assert(buffer && p == buffer);
    std::free(p);
    buffer = nullptr;
    ++releases;
}
bool airpaper::setPanelIdle() {
    ++idleCalls;
    return idleOk;
}
bool airpaper::showPanel(const uint8_t *frame, PanelResult *result) {
    assert(frame == buffer && result);
    ++attempts;
    return showPanel(frame, recorder, result);
}

static void boot(bool idle = true, bool ram = true) {
    assert(!buffer);
    input.clear();
    clockUs = idleCalls = allocations = releases = attempts = 0;
    idleOk = idle;
    memoryOk = ram;
    recorder = Recorder{};
    setup();
    loop();
    assert(idleCalls == 1 && !allocations && !attempts);
}

static void send(const std::string &s) {
    input += s;
    for (size_t i = 0; i <= s.size(); ++i) loop();
}

// Read the physical transfer order, independently of the drawing code.
static int ink(int x, int y) {
    int offset = x * 720 + 719 - y;
    return (recorder.wire.at(offset / 2) >> ((offset & 1) ? 0 : 4)) & 15;
}
static void checkPattern() {
    assert(recorder.wire.size() == 172800);
    for (int x = 0; x < 480; ++x) assert(!ink(x, 0) && !ink(x, 719));
    for (int y = 0; y < 720; ++y) assert(!ink(0, y) && !ink(479, y));
    const int colors[] = {0, 1, 2, 3, 5, 6};
    for (int i = 0; i < 6; ++i)
        for (int x = 24; x < 456; ++x) assert(ink(x, 140 + i * 88) == colors[i]);
    assert(!ink(240, 18) && !ink(240, 64)); // Up arrow
    assert(ink(220, 18) == 1 && !ink(220, 44) && ink(220, 64) == 1);
    for (int i = 0; i < 4; ++i) {
        int x = 30 + i * 32;
        assert(ink(x, 42) == (i >= 1) && ink(479 - x, 42) == (i >= 2));
        assert(ink(479 - x, 677) == (i >= 3) && ink(x, 677) == 0);
    }
}

int main() {
    boot();
    send("test\n TEST\nTEST \nTEST!\nXTEST\nTEST\rX\nTEST\r\r\n");
    send(std::string("TEST\0\n", 6));
    send(std::string(512, 'X') + "TEST\n");
    send("TE");
    send("ST\r");
    assert(!allocations && !attempts);
    send("\nTEST\n");
    send("TEST\n");
    assert(attempts == 1 && allocations == 1 && releases == 1 && recorder.cmd == 7);
    checkPattern();

    boot(false);
    send("TEST\n");
    assert(!allocations && !attempts);
    boot(true, false);
    send("TEST\nTEST\n");
    assert(allocations == 1 && !attempts && !releases);
    boot();
    recorder.missingBusy = true;
    send("TEST\nTEST\n");
    assert(attempts == 1 && recorder.cmd == 0x12 && recorder.stops == 1);
    assert(allocations == 1 && releases == 1 && !buffer);
    std::puts("panel check: exact serial command, six bars, orientation, one shot and failures verified");
}
