#pragma once
#include "display/panel.h"

#include <array>
#include <cassert>
#include <cstdio>
#include <vector>

using namespace airpaper;
using Bytes = std::vector<uint8_t>;
using Words = std::vector<int>;

// Monotonic virtual time starts just before counter rollover. DRF asserts
// BUSY only after a short delay, and POF takes 70 ms to become idle.
struct Recorder final : PanelBus {
    std::array<uint8_t, BlockBytes> buffer{};
    Bytes wire;
    Words traffic, resets;
    int starts = 0, stops = 0, calls = 0, failOn = -1, stuckAt = -1;
    int cmd = 0;
    bool missingBusy = false, noMemory = false, failStop = false;
    uint32_t now = UINT32_MAX - 100, since = now;

    uint8_t *start() override {
        ++starts;
        return noMemory ? nullptr : buffer.data();
    }
    bool stop() override { ++stops; return !failStop; }
    bool resetLevel(bool high) override {
        if (++calls == failOn) return false;
        resets.push_back(high);
        return true;
    }
    bool send(bool data, const uint8_t *p, size_t n) override {
        if (++calls == failOn) return false;
        if (n != 1) {
            assert(data && cmd == 0x10 && n == BlockBytes && p == buffer.data());
            wire.insert(wire.end(), p, p + n);
            return true;
        }
        traffic.push_back(*p + (data ? 0x100 : 0));
        if (!data) {
            if (*p == 0x04) assert(wire.size() == FrameSize);
            if (*p == 0x12) assert(now - since >= 32);
            if (*p == 0x02) assert(now - since >= 250);
            if (*p == 0x07) assert(now - since >= 90);
            cmd = *p;
            since = now;
        }
        return true;
    }
    bool ready() override {
        if (cmd == stuckAt) return false;
        if (cmd == 0x04) return now - since >= 22;
        if (cmd == 0x12) return missingBusy || now - since < 30 || now - since >= 250;
        if (cmd == 0x02) return now - since >= 70;
        return true;
    }
    uint32_t nowMs() override { return now; }
    void pauseMs(uint32_t ms) override { now += ms; }
};
