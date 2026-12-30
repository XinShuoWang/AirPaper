// Real sketch, firmware and patched ESP32Drop public headers. Only startup
// calls and the Arduino/IDF peripherals are simulated. No radio, TLS or SDK.
#include "../../firmware/AirPaper/AirPaper.ino"
#include <Arduino.h>
#include <ESP32AWDL.h>
#include <ESP32Drop.h>
#include <esp_heap_caps.h>
#include <esp_timer.h>
#include "receive/hooks.h"
#include "ad_pack.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include <cassert>
#include <cstdlib>
#include <iostream>
#include <iterator>
#include <string>
#include <thread>
#include <vector>

static std::string scenario;
static std::atomic<int64_t> ms{0};
static int bootStep, psram, touches, resets, refreshes, cmd;
static int level[18], mode[18];
static bool bus, device;
static void *dma;
static size_t sent;
static int64_t refreshAt;

int64_t esp_timer_get_time() { return ms.load() * 1000; }
void delay(unsigned n) { ms += n; }
void vTaskDelay(unsigned n) { delay(n); }
esp_err_t awdl_begin() {
    assert(!airpaper_available() && !airpaper_open());
    ++bootStep;
    return scenario == "awdl" ? -1 : ESP_OK;
}
int ad_begin(const char *name, uint32_t limit) {
    assert(bootStep == 1 && !strcmp(name, "AirPaper") && limit == airpaper::Archive::MaxArchive);
    // The listener can call back before ad_begin returns.
    assert(!airpaper_available() && !airpaper_open());
    ++bootStep;
    return scenario == "drop" ? -1 : 0;
}

void ad_stats_read(AdStatus *s) {
    assert(scenario == "debug" && bootStep == 2);
    *s = {};
    s->tls_alg = "none";
    if (ms >= 10000) {
        s->tls_alg = "EC";
        s->query_seen = 9;
        s->resp_tx = 8;
        s->tcp_accept = 7;
        s->tls_ok = 6;
        s->discover_ok = 5;
        s->ask_ok = 4;
        s->file_err = 3;
        strcpy(s->file_errmsg, "do-not-log");
    }
    if (ms >= 15000) s->upload_ok = 1;
}

size_t heap_caps_get_largest_free_block(unsigned caps) {
    assert(scenario == "debug" && caps == (MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
    return 23456;
}

void *heap_caps_malloc(size_t n, unsigned caps) {
    if (caps & MALLOC_CAP_DMA) {
        assert(scenario != "debug");
        assert(!dma && n == 2880 && caps == (MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
        if (scenario == "dma") return nullptr;
        return dma = std::malloc(n);
    }
    assert(caps == (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (!psram++) assert(n == sizeof(airpaper::Storage));
    return scenario == "ram" ? nullptr : std::malloc(n);
}
void heap_caps_free(void *p) { assert(p == dma); std::free(p); dma = nullptr; }

int gpio_config(const gpio_config_t *cfg) {
    ++touches;
    assert(!(cfg->pin_bit_mask >> 18)); // no external rail control
    if (scenario == "idle" || (scenario == "idle-cleanup" && refreshes)) return -1;
    for (int i = 0; i < 18; ++i) if ((cfg->pin_bit_mask >> i) & 1) mode[i] = cfg->mode;
    return ESP_OK;
}
int gpio_set_level(gpio_num_t pin, int v) {
    ++touches;
    assert(pin < 18);
    if (pin == 15 && !v) ++resets;
    level[pin] = v;
    return ESP_OK;
}
static void assertIdle() {
    for (int i : {5,15,16,17}) assert(mode[i] == GPIO_MODE_OUTPUT && level[i]);
    for (int i : {6,7}) assert(mode[i] == GPIO_MODE_OUTPUT && !level[i]);
    assert(mode[4] == GPIO_MODE_INPUT);
}
int gpio_get_level(gpio_num_t pin) {
    ++touches;
    assert(pin == 4 && mode[4] == GPIO_MODE_INPUT);
    if (cmd == 0x12 && scenario == "busy-high") return 1;
    if (cmd == 0x12 && scenario == "busy-low") return 0;
    return cmd != 0x12 || ms - refreshAt >= 100;
}
int spi_bus_initialize(int host, const spi_bus_config_t *cfg, int ch) {
    ++touches;
    assert(!bus && host == SPI2_HOST && ch == SPI_DMA_CH_AUTO);
    assert(cfg->mosi_io_num == 7 && cfg->sclk_io_num == 6 && cfg->max_transfer_sz == 2880);
    assertIdle();
    bus = true;
    return ESP_OK;
}
int spi_bus_add_device(int host, const spi_device_interface_config_t *cfg, spi_device_handle_t *out) {
    assert(bus && host == SPI2_HOST && cfg->spics_io_num == 5 && !cfg->mode && cfg->clock_speed_hz == 2000000);
    if (scenario == "spi") return -1;
    device = true;
    *out = &device;
    return ESP_OK;
}
int spi_device_polling_transmit(spi_device_handle_t h, spi_transaction_t *t) {
    assert(h == &device && device && level[17]);
    if (t->length == 8) {
        assert(t->flags == SPI_TRANS_USE_TXDATA);
        if (!level[16]) {
            cmd = t->tx_data[0];
            if (cmd == 0x12) { ++refreshes; refreshAt = ms; }
        }
    } else {
        assert(level[16] && !t->flags && t->tx_buffer == dma && cmd == 0x10 && t->length == 2880*8);
        if (scenario == "write-cleanup") return -1;
        sent += t->length / 8;
    }
    return ESP_OK;
}
int spi_bus_remove_device(spi_device_handle_t h) {
    assert(device && h == &device);
    device = false;
    return ESP_OK;
}
int spi_bus_free(int host) {
    assert(bus && !device && host == SPI2_HOST);
    bus = false;
    // A released peripheral no longer keeps the powered panel's lines driven.
    for (int i : {5,6,7}) mode[i] = GPIO_MODE_INPUT;
    return (scenario == "cleanup" || scenario == "write-cleanup") ? -1 : ESP_OK;
}

int main(int argc, char **argv) {
    assert(argc == 2);
    scenario = argv[1];
    setup();
    loop();
    if (scenario == "idle") {
        assert(touches && !bootStep && !dma && !bus && !refreshes && !airpaper_available());
        return 0;
    }
#if AIRPAPER_NO_PANEL
    assert(!touches);
#else
    assertIdle();
#endif
    const int bootTouches = touches;
    assert(!dma && psram == 1 && !resets && !sent && !refreshes);
    assert(bootStep == (scenario == "ram" ? 0 : scenario == "awdl" ? 1 : 2));
    if (bootStep != 2 || scenario == "drop") {
        ms = 5000;
        loop();
        assert(!airpaper_available());
        assert(!airpaper_open());
        assert(!bus);
        return 0;
    }
    assert(airpaper_available());
    // The listener task may be running well before TLS has initialized.
    // Run both builds over the same interval to catch debug output in production.
    for (int t : {4999, 5000, 9999, 10000}) {
        ms = t;
        loop();
    }

    std::vector<uint8_t> jpeg(std::istreambuf_iterator<char>(std::cin), {});
    AdPackFile file{"photo.jpg", jpeg.data(), uint32_t(jpeg.size()), 0};
    std::vector<uint8_t> raw(ad_pack_bound(&file, 1));
    assert(ad_pack_cpio(raw.data(), raw.size(), &file, 1) == raw.size());
    assert(raw.size() < airpaper::RingSize && airpaper_open() && airpaper_feed(raw.data(), raw.size()));
    std::thread producer([] { assert(airpaper_finish()); });
    loop(); // Decode first; wait for the producer to commit.
    producer.join();
    assert(touches == bootTouches && psram >= 2);
    loop();
    loop();
    assert(!airpaper_open() && !bus && !device && !dma);
    if (scenario == "debug") {
        ms = 15000;
        loop(); // upload_ok is updated by the TLS task after the photo is committed
        assert(!touches && !resets && !sent && !refreshes);
        return 0;
    }
    if (scenario == "dma") assert(touches == bootTouches);
    if (scenario != "idle-cleanup") assertIdle();
    if (scenario == "ok" || scenario == "cleanup" || scenario == "idle-cleanup")
        assert(resets == 2 && sent == 172800 && refreshes == 1 && cmd == 7);
    else if (scenario == "busy-high" || scenario == "busy-low")
        assert(resets == 2 && sent == 172800 && refreshes == 1 && cmd == 0x12);
    else assert(!sent && !refreshes);
}
