#include "spi_panel.h"

#if defined(ARDUINO_ARCH_ESP32) && !AIRPAPER_NO_PANEL
#include "pcb20261113.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace airpaper {
namespace {
using namespace pcb20261113;

bool configure(gpio_num_t pin, gpio_mode_t mode) {
    gpio_config_t cfg{};
    cfg.pin_bit_mask = 1ULL << pin;
    cfg.mode = mode;
    return gpio_config(&cfg) == ESP_OK;
}

bool drive(gpio_num_t pin, int level) {
    return gpio_set_level(pin, level) == ESP_OK && configure(pin, GPIO_MODE_OUTPUT);
}

class SpiPanel final : public PanelBus {
    uint8_t *dma_ = nullptr;
    bool ownsBus_ = false;
    spi_device_handle_t device_ = nullptr;
public:
    uint8_t *start() override {
        dma_ = static_cast<uint8_t *>(heap_caps_malloc(BlockBytes,
            MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
        if (!dma_) return nullptr;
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
        if (dma_ && !setPanelIdle()) ok = false;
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

bool setPanelIdle() {
    // VCC stays present until USB is unplugged. Deselect before driving CLK.
    // Removing the SPI device can reset its pins, so restore the GPIO modes too.
    return drive(Cs, 1) && drive(CsS, 1) && drive(Rst, 1) && drive(Dc, 1) &&
           drive(Clk, 0) && drive(Din, 0) && configure(Busy, GPIO_MODE_INPUT);
}

bool showPanel(const uint8_t *frame, PanelResult *result) {
    SpiPanel device;
    return showPanel(frame, device, result);
}

} // namespace airpaper
#endif
