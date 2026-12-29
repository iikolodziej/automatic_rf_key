#pragma once
#include <stdint.h>
#include "esp_err.h"
typedef struct { int mosi_io_num, miso_io_num, sclk_io_num, quadwp_io_num, quadhd_io_num; } spi_bus_config_t;
typedef struct { int clock_speed_hz, mode, spics_io_num, queue_size; } spi_device_interface_config_t;
typedef struct { int length, flags; uint8_t tx_data[4], rx_data[4]; } spi_transaction_t;
typedef void *spi_device_handle_t;
enum { SPI2_HOST = 1, SPI_DMA_DISABLED = 0, SPI_TRANS_USE_TXDATA = 4, SPI_TRANS_USE_RXDATA = 8 };
esp_err_t spi_bus_initialize(int, const spi_bus_config_t *, int);
esp_err_t spi_bus_add_device(int, const spi_device_interface_config_t *, spi_device_handle_t *);
esp_err_t spi_device_transmit(spi_device_handle_t, spi_transaction_t *);
