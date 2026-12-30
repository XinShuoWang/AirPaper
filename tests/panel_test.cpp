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

    using Stage = PanelStage;
    using Cleanup = PanelCleanup;
    PanelResult result;
    Recorder ok;
    assert(showPanel(frame.data(), ok, &result));
    assert(result.stage == Stage::Complete && result.cleanup == Cleanup::Ok);
    assert(ok.wire == expected && ok.wire.size() == 172800);
    assert(ok.starts == 1 && ok.stops == 1);
    assert(ok.resets == Words({0, 1, 0, 1}));
    assert(ok.traffic == Words({0xe9, 0x101, 0x10, 0x04, 0x12, 0x100,
                                0x02, 0x100, 0x07, 0x1a5}));

    // Four reset edges, three setup writes, sixty data blocks, PON, DRF,
    // POF and sleep. Failure while stopping must preserve the first fault.
    const struct { Stage stage; int count; } phases[] = {
        {Stage::Reset, 4}, {Stage::Prepare, 3}, {Stage::WriteFrame, 60},
        {Stage::PowerOn, 1}, {Stage::Refresh, 2}, {Stage::PowerOff, 2}, {Stage::Sleep, 2}
    };
    for (bool failStop : {false, true}) {
        int io = 0;
        for (auto phase : phases) {
            for (int n = 0; n < phase.count; ++n) {
                Recorder bus;
                bus.failOn = ++io;
                bus.failStop = failStop;
                assert(!showPanel(frame.data(), bus, &result));
                assert(bus.calls == io && bus.stops == 1);
                assert(result.stage == phase.stage);
                assert(result.cleanup == (failStop ? Cleanup::Error : Cleanup::Ok));
            }
        }
        assert(io == ok.calls);
    }
    const struct { int command; Stage expected; } waits[] = {
        {0, Stage::ResetReady}, {0x10, Stage::FrameReady}, {0x04, Stage::PowerOnReady},
        {0x12, Stage::RefreshReady}, {0x02, Stage::PowerOffReady}
    };
    for (auto wait : waits) {
        Recorder bus;
        bus.stuckAt = wait.command;
        assert(!showPanel(frame.data(), bus, &result));
        assert(result.stage == wait.expected && result.cleanup == Cleanup::Ok);
        assert(bus.cmd == wait.command && bus.stops == 1);
        const uint32_t timeout = wait.command == 0x12 ? 180000 : 60000;
        assert(bus.now - bus.since >= timeout && bus.now - bus.since < timeout + 100);
    }
    Recorder high;
    high.missingBusy = true;
    assert(!showPanel(frame.data(), high, &result));
    assert(result.stage == Stage::BusyAssert && result.cleanup == Cleanup::Ok);
    assert(high.cmd == 0x12 && high.now - high.since == 1000 && high.stops == 1);

    Recorder startup, shutdown, invalid;
    startup.noMemory = true;
    shutdown.failStop = true;
    assert(!showPanel(frame.data(), startup, &result) && !startup.calls && startup.stops == 1);
    assert(result.stage == Stage::Start && result.cleanup == Cleanup::Ok);
    assert(!showPanel(frame.data(), shutdown, &result) && shutdown.stops == 1);
    assert(result.stage == Stage::Cleanup && result.cleanup == Cleanup::Error);
    assert(!showPanel(nullptr, invalid, &result));
    assert(result.stage == Stage::InvalidFrame && result.cleanup == Cleanup::Skipped);
    for (uint8_t v : {0x04, 0x7f, 0x40, 0xf0}) {
        frame.back() = v;
        assert(!showPanel(frame.data(), invalid, &result));
        assert(!invalid.starts && !invalid.stops);
        assert(result.stage == Stage::InvalidFrame && result.cleanup == Cleanup::Skipped);
    }
    std::printf("panel: verified %zu SPI bytes, reset/refresh/sleep, BUSY failures and %d I/O faults with and without cleanup failure\n",
                ok.wire.size(), ok.calls);
}
