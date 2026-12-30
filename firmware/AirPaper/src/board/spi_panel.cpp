#include "spi_panel.h"

#if defined(ARDUINO_ARCH_ESP32) && !AIRPAPER_NO_PANEL
#include "pcb20261113.h"
#include "../display/panel.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace airpaper {
namespace {
using namespace pcb20261113;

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
        pauseMs(PowerSettlingMs);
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
        if (spi_bus_initialize(Host, &bus, SPI_DMA_CH_AUTO) != ESP_OK) return nullptr;
        ownsBus_ = true;
        spi_device_interface_config_t cfg{};
        cfg.spics_io_num = Cs;
        cfg.mode = Mode;
        cfg.clock_speed_hz = ClockHz;
        cfg.queue_size = 1;
        cfg.flags = SPI_DEVICE_NO_DUMMY;
        spi_device_handle_t dev = nullptr;
        if (spi_bus_add_device(Host, &cfg, &dev) != ESP_OK) return nullptr;
        device_ = dev;
        return dma_;
    }

    bool stop() override {
        bool ok = true;
        if (device_ && spi_bus_remove_device(device_) != ESP_OK) ok = false;
        if (ownsBus_ && spi_bus_free(Host) != ESP_OK) ok = false;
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

} // namespace airpaper
#endif
