#include "fake_panel.h"

int main() {
    // Independent pixel-wise reference. Start with random dense logical
    // colors so neighboring columns, rows and nibbles are distinguishable.
    const uint8_t colors[] = {0, 1, 2, 3, 5, 6};
    Bytes frame(FrameSize), expected(FrameSize);
    uint32_t state = 127;
    for (int y = 0; y < PanelHeight; ++y) {
        for (int x = 0; x < PanelWidth; ++x) {
            state = state * 1664525u + 1013904223u;
            const uint8_t v = colors[(state >> 16) % 6];
            const int a = y * PanelWidth + x;
            const int b = x * PanelHeight + (PanelHeight - 1 - y);
            frame[a / 2] |= uint8_t(v << ((a & 1) ? 0 : 4));
            expected[b / 2] |= uint8_t(v << ((b & 1) ? 0 : 4));
        }
    }

    Recorder ok;
    assert(showPanel(frame.data(), ok));
    assert(ok.wire == expected && ok.wire.size() == 172800);
    assert(ok.starts == 1 && ok.stops == 1);
    assert(ok.resets == Words({0, 1, 0, 1}));
    assert(ok.traffic == Words({0xe9, 0x101, 0x10, 0x04, 0x12, 0x100,
                                0x02, 0x100, 0x07, 0x1a5}));

    for (int i = 1; i <= ok.calls; ++i) {
        Recorder bus;
        bus.failOn = i;
        assert(!showPanel(frame.data(), bus));
        assert(bus.calls == i && bus.stops == 1);
    }
    for (int stage : {0, 0x10, 0x04, 0x12, 0x02}) {
        Recorder bus;
        bus.stuckAt = stage;
        assert(!showPanel(frame.data(), bus));
        assert(bus.cmd == stage && bus.stops == 1);
        const uint32_t timeout = stage == 0x12 ? 180000 : 60000;
        assert(bus.now - bus.since >= timeout && bus.now - bus.since < timeout + 100);
    }
    Recorder high;
    high.missingBusy = true;
    assert(!showPanel(frame.data(), high));
    assert(high.cmd == 0x12 && high.now - high.since == 1000 && high.stops == 1);

    Recorder startup, shutdown, invalid;
    startup.noMemory = true;
    shutdown.failStop = true;
    assert(!showPanel(frame.data(), startup) && !startup.calls && startup.stops == 1);
    assert(!showPanel(frame.data(), shutdown) && shutdown.stops == 1);
    assert(!showPanel(nullptr, invalid));
    for (uint8_t v : {0x04, 0x7f, 0x40, 0xf0}) {
        frame.back() = v;
        assert(!showPanel(frame.data(), invalid) && !invalid.starts);
    }
    std::printf("panel: verified %zu SPI bytes, reset/refresh/sleep, BUSY failures and %d I/O faults\n",
                ok.wire.size(), ok.calls);
}
