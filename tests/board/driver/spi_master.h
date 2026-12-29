#pragma once
#include <stdint.h>
#include <stddef.h>
enum { SPI2_HOST=2, SPI_DMA_CH_AUTO=3, SPI_DEVICE_NO_DUMMY=4, SPI_TRANS_USE_TXDATA=8 };
using spi_device_handle_t = void *;
struct spi_bus_config_t {
    int mosi_io_num, sclk_io_num, miso_io_num, quadwp_io_num, quadhd_io_num, max_transfer_sz;
};
struct spi_device_interface_config_t { int spics_io_num, mode, clock_speed_hz, queue_size, flags; };
struct spi_transaction_t {
    uint32_t flags;
    size_t length;
    union { uint8_t tx_data[4]; const void *tx_buffer; };
};
int spi_bus_initialize(int, const spi_bus_config_t *, int);
int spi_bus_add_device(int, const spi_device_interface_config_t *, spi_device_handle_t *);
int spi_device_polling_transmit(spi_device_handle_t, spi_transaction_t *);
int spi_bus_remove_device(spi_device_handle_t);
int spi_bus_free(int);
