#include "panel.h"

// JD7601 timing, pinouts and wire format checked against the SR-EPD37
// examples at https://github.com/super-rocket/SR-EPD37-480X720/tree/15f78d486a2fe27e86e53b9d1e333ccc1d521dcf/software/examples
namespace airpaper {
namespace {

constexpr uint32_t ReadyMs = 60000;
constexpr uint32_t RefreshMs = 180000;
constexpr uint32_t AssertMs = 1000;

bool waitFor(PanelBus &bus, bool high, uint32_t timeout) {
    const uint32_t start = bus.nowMs();
    while (bus.ready() != high) {
        if (bus.nowMs() - start >= timeout) return false;
        bus.pauseMs(2);
    }
    return true;
}

bool command(PanelBus &bus, uint8_t code, int argument = -1) {
    if (!bus.send(false, &code, 1)) return false;
    if (argument < 0) return true;
    const uint8_t value = uint8_t(argument);
    return bus.send(true, &value, 1);
}

bool streamFrame(const uint8_t *frame, PanelBus &bus, uint8_t *block) {
    constexpr int Row = PanelWidth / 2;
    constexpr int Column = PanelHeight / 2;
    constexpr int Pairs = PanelBus::BlockBytes / Column / 2;
    static_assert(Row % Pairs == 0 && PanelHeight % 2 == 0, "incomplete panel block");
    // Transpose two rows at a time. Each byte pair supplies two adjacent
    // columns, both scanning from Y=719 down to Y=0.
    for (int x = 0; x < Row; x += Pairs) {
        for (int y = PanelHeight - 1; y > 0; y -= 2) {
            const auto *lower = frame + y * Row + x;
            const auto *upper = lower - Row;
            const int offset = (PanelHeight - 1 - y) / 2;
            for (int i = 0; i < Pairs; ++i) {
                const uint8_t a = lower[i], b = upper[i];
                auto *dst = block + 2 * i * Column + offset;
                dst[0] = uint8_t((a & 0xf0) | (b >> 4));
                dst[Column] = uint8_t((a << 4) | (b & 0x0f));
            }
        }
        if (!bus.send(true, block, PanelBus::BlockBytes)) return false;
    }
    return true;
}

PanelStage refresh(const uint8_t *frame, PanelBus &bus, uint8_t *block) {
    using Stage = PanelStage;
    for (int pulse = 0; pulse < 2; ++pulse) {
        if (!bus.resetLevel(false)) return Stage::Reset;
        bus.pauseMs(20);
        if (!bus.resetLevel(true)) return Stage::Reset;
        bus.pauseMs(10);
    }
    if (!waitFor(bus, true, ReadyMs)) return Stage::ResetReady;
    bus.pauseMs(10);
    if (!command(bus, 0xe9, 1) || !command(bus, 0x10)) return Stage::Prepare;
    if (!waitFor(bus, true, ReadyMs)) return Stage::FrameReady;
    if (!streamFrame(frame, bus, block)) return Stage::WriteFrame;

    if (!command(bus, 0x04)) return Stage::PowerOn;
    bus.pauseMs(10);
    if (!waitFor(bus, true, ReadyMs)) return Stage::PowerOnReady;
    bus.pauseMs(10);

    // DRF must actually drive BUSY low. A disconnected, stuck-high line
    // must never be mistaken for a completed refresh.
    if (!command(bus, 0x12, 0)) return Stage::Refresh;
    if (!waitFor(bus, false, AssertMs)) return Stage::BusyAssert;
    bus.pauseMs(10);
    if (!waitFor(bus, true, RefreshMs)) return Stage::RefreshReady;

    // Turn off the controller's drive voltages before sleep. VCC stays on.
    if (!command(bus, 0x02, 0)) return Stage::PowerOff;
    bus.pauseMs(10);
    if (!waitFor(bus, true, ReadyMs)) return Stage::PowerOffReady;
    bus.pauseMs(20);
    return command(bus, 0x07, 0xa5) ? Stage::Complete : Stage::Sleep;
}

bool validColor(int v) { return v <= 3 || v == 5 || v == 6; }

} // namespace

bool showPanel(const uint8_t *frame, PanelBus &bus, PanelResult *result) {
    if (result) *result = {PanelStage::InvalidFrame, PanelCleanup::Skipped};
    if (!frame) return false;
    for (size_t i = 0; i < FrameSize; ++i) {
        if (!validColor(frame[i] >> 4) || !validColor(frame[i] & 15)) return false;
    }
    uint8_t *block = bus.start();
    PanelStage stage = block ? refresh(frame, bus, block) : PanelStage::Start;
    const bool stopped = bus.stop();
    if (!stopped && stage == PanelStage::Complete) stage = PanelStage::Cleanup;
    if (result) *result = {stage, stopped ? PanelCleanup::Ok : PanelCleanup::Error};
    return stage == PanelStage::Complete;
}

const char *PanelResult::stageName() const {
    switch (stage) {
        case PanelStage::Complete:      return "complete";
        case PanelStage::InvalidFrame:  return "invalid_frame";
        case PanelStage::Start:         return "start";
        case PanelStage::Reset:         return "reset";
        case PanelStage::ResetReady:    return "reset_ready";
        case PanelStage::Prepare:       return "prepare";
        case PanelStage::FrameReady:    return "frame_ready";
        case PanelStage::WriteFrame:    return "write_frame";
        case PanelStage::PowerOn:       return "power_on";
        case PanelStage::PowerOnReady:  return "power_on_ready";
        case PanelStage::Refresh:       return "refresh";
        case PanelStage::BusyAssert:    return "busy_assert";
        case PanelStage::RefreshReady:  return "refresh_ready";
        case PanelStage::PowerOff:      return "power_off";
        case PanelStage::PowerOffReady: return "power_off_ready";
        case PanelStage::Sleep:         return "sleep";
        case PanelStage::Cleanup:       return "cleanup";
    }
    return "unknown";
}

const char *PanelResult::cleanupName() const {
    switch (cleanup) {
        case PanelCleanup::Skipped: return "SKIPPED";
        case PanelCleanup::Ok:      return "OK";
        case PanelCleanup::Error:   return "ERROR";
    }
    return "UNKNOWN";
}

} // namespace airpaper
