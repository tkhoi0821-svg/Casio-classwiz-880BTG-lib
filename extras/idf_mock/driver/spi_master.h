#pragma once
#include <stddef.h>
#include <stdint.h>
#include "gpio.h"
typedef enum { SPI2_HOST = 1, SPI3_HOST = 2 } spi_host_device_t;
#define SPI_DMA_CH_AUTO 3
typedef struct { union { int mosi_io_num; int data0_io_num; }; union { int miso_io_num; int data1_io_num; }; int sclk_io_num;
                 union { int quadwp_io_num; int data2_io_num; }; union { int quadhd_io_num; int data3_io_num; }; int max_transfer_sz; uint32_t flags; int intr_flags; } spi_bus_config_t;
#define SPI_DEVICE_TXBIT_LSBFIRST 1
#define SPI_DEVICE_RXBIT_LSBFIRST 2
typedef struct { uint8_t command_bits, address_bits, dummy_bits, mode; uint16_t duty_cycle_pos; int clock_speed_hz; int spics_io_num; uint32_t flags; int queue_size; } spi_device_interface_config_t;
#define SPI_TRANS_USE_TXDATA 1
typedef struct { uint32_t flags; uint16_t cmd; uint64_t addr; size_t length; size_t rxlength; void* user; union { const void* tx_buffer; uint8_t tx_data[4]; }; union { void* rx_buffer; uint8_t rx_data[4]; }; } spi_transaction_t;
typedef struct spi_device_t* spi_device_handle_t;
esp_err_t spi_bus_initialize(spi_host_device_t h, const spi_bus_config_t* c, int dma);
esp_err_t spi_bus_free(spi_host_device_t h);
esp_err_t spi_bus_add_device(spi_host_device_t h, const spi_device_interface_config_t* c, spi_device_handle_t* out);
esp_err_t spi_bus_remove_device(spi_device_handle_t d);
esp_err_t spi_device_polling_transmit(spi_device_handle_t d, spi_transaction_t* t);
