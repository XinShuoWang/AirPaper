#include "panel.h"

#ifdef ARDUINO_ARCH_ESP32
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#endif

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

bool refresh(const uint8_t *frame, PanelBus &bus, uint8_t *block) {
    for (int pulse = 0; pulse < 2; ++pulse) {
        if (!bus.resetLevel(false)) return false;
        bus.pauseMs(20);
        if (!bus.resetLevel(true)) return false;
        bus.pauseMs(10);
    }
    if (!waitFor(bus, true, ReadyMs)) return false;
    bus.pauseMs(10);
    if (!command(bus, 0xe9, 1) || !command(bus, 0x10) ||
        !waitFor(bus, true, ReadyMs) || !streamFrame(frame, bus, block)) return false;

    if (!command(bus, 0x04)) return false; // PON
    bus.pauseMs(10);
    if (!waitFor(bus, true, ReadyMs)) return false;
    bus.pauseMs(10);

    // DRF must actually drive BUSY low. A disconnected, stuck-high line
    // must never be mistaken for a completed refresh.
    if (!command(bus, 0x12, 0) || !waitFor(bus, false, AssertMs)) return false;
    bus.pauseMs(10);
    if (!waitFor(bus, true, RefreshMs)) return false;

    if (!command(bus, 0x02, 0)) return false; // POF
    bus.pauseMs(10);
    if (!waitFor(bus, true, ReadyMs)) return false;
    bus.pauseMs(20);
    return command(bus, 0x07, 0xa5); // deep sleep
}

bool validColor(int v) { return v <= 3 || v == 5 || v == 6; }

} // namespace

bool showPanel(const uint8_t *frame, PanelBus &bus) {
    if (!frame) return false;
    for (size_t i = 0; i < FrameSize; ++i) {
        if (!validColor(frame[i] >> 4) || !validColor(frame[i] & 15)) return false;
    }
    uint8_t *block = bus.start();
    const bool done = block && refresh(frame, bus, block);
    return bus.stop() && done;
}

#ifdef ARDUINO_ARCH_ESP32
namespace {

// SR-EPD37 six-color frame board PCB20261113. GPIO18 only drives a switch.
constexpr auto Din = GPIO_NUM_7, Clk = GPIO_NUM_6, Cs = GPIO_NUM_5;
constexpr auto Dc = GPIO_NUM_16, Rst = GPIO_NUM_15, Busy = GPIO_NUM_4;
constexpr auto CsS = GPIO_NUM_17, PwrN = GPIO_NUM_18;
constexpr uint64_t pin(gpio_num_t n) { return 1ULL << n; }
bool configure(uint64_t pins, gpio_mode_t mode) {
    gpio_config_t cfg{};
    cfg.pin_bit_mask = pins;
    cfg.mode = mode;
    return gpio_config(&cfg) == ESP_OK;
}

class SpiPanel final : public PanelBus {
    uint8_t *dma_ = nullptr;
    bool ownsBus_ = false;
    spi_device_handle_t device_ = nullptr;
    bool switchReady_ = false;
    static constexpr uint64_t Signals = pin(Din) | pin(Clk) | pin(Cs) | pin(CsS) |
                                        pin(Dc) | pin(Rst) | pin(Busy);
public:
    uint8_t *start() override {
        dma_ = static_cast<uint8_t *>(heap_caps_malloc(BlockBytes,
            MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
        if (!dma_) return nullptr;
        if (!configure(Signals, GPIO_MODE_INPUT) || gpio_set_level(PwrN, 1) != ESP_OK ||
            !configure(pin(PwrN), GPIO_MODE_OUTPUT)) return nullptr;
        switchReady_ = true;
        if (gpio_set_level(PwrN, 0) != ESP_OK) return nullptr;
        pauseMs(150);
        if (gpio_set_level(CsS, 1) != ESP_OK || !configure(pin(CsS), GPIO_MODE_OUTPUT))
            return nullptr;
        if (gpio_set_level(Cs, 1) != ESP_OK || gpio_set_level(Dc, 1) != ESP_OK ||
            gpio_set_level(Rst, 1) != ESP_OK ||
            !configure(pin(Cs) | pin(Dc) | pin(Rst), GPIO_MODE_OUTPUT) ||
            !configure(pin(Busy), GPIO_MODE_INPUT)) return nullptr;

        spi_bus_config_t bus{};
        bus.mosi_io_num = Din;
        bus.sclk_io_num = Clk;
        bus.miso_io_num = bus.quadwp_io_num = bus.quadhd_io_num = -1;
        bus.max_transfer_sz = BlockBytes;
        if (spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO) != ESP_OK) return nullptr;
        ownsBus_ = true;
        spi_device_interface_config_t cfg{};
        cfg.spics_io_num = Cs;
        cfg.mode = 0;
        cfg.clock_speed_hz = 2000000;
        cfg.queue_size = 1;
        cfg.flags = SPI_DEVICE_NO_DUMMY;
        spi_device_handle_t dev = nullptr;
        if (spi_bus_add_device(SPI2_HOST, &cfg, &dev) != ESP_OK) return nullptr;
        device_ = dev;
        return dma_;
    }

    bool stop() override {
        bool ok = true;
        if (device_ && spi_bus_remove_device(device_) != ESP_OK) ok = false;
        if (ownsBus_ && spi_bus_free(SPI2_HOST) != ESP_OK) ok = false;
        if (switchReady_) {
            // High impedance first prevents back-powering the unpowered panel.
            if (!configure(Signals, GPIO_MODE_INPUT)) ok = false;
            if (gpio_set_level(PwrN, 1) != ESP_OK) ok = false;
        }
        heap_caps_free(dma_);
        return ok;
    }

    bool resetLevel(bool high) override { return gpio_set_level(Rst, high) == ESP_OK; }
    bool ready() override { return gpio_get_level(Busy) != 0; }
    uint32_t nowMs() override { return uint32_t(esp_timer_get_time() / 1000); }
    void pauseMs(uint32_t ms) override { vTaskDelay(pdMS_TO_TICKS(ms) + 1); }

    bool send(bool data, const uint8_t *bytes, size_t n) override {
        if (gpio_set_level(Dc, data) != ESP_OK) return false;
        spi_transaction_t t{};
        t.length = n * 8;
        if (n == 1) {
            t.flags = SPI_TRANS_USE_TXDATA;
            t.tx_data[0] = *bytes;
        } else {
            t.tx_buffer = bytes;
        }
        return spi_device_polling_transmit(device_, &t) == ESP_OK;
    }
};

} // namespace

bool showPanel(const uint8_t *frame) {
    SpiPanel device;
    return showPanel(frame, device);
}
#endif

} // namespace airpaper
