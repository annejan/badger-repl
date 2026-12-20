// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// As much of ESP-IDF as main/ink.c, lamps.c and touch.c use, for sim/drivers.c

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef int esp_err_t;
enum { ESP_OK, ESP_FAIL };
void bad(const char* what);
#define ESP_ERROR_CHECK(x) ((x) == ESP_OK ? (void)0 : bad(#x))
#define DMA_ATTR

int64_t esp_timer_get_time(void);
void    vTaskDelay(unsigned ms);
#define pdMS_TO_TICKS(ms) (ms)

typedef struct {
    uint64_t pin_bit_mask;
    int      mode, pull_up_en, pull_down_en;
} gpio_config_t;
enum { GPIO_MODE_INPUT = 1, GPIO_MODE_OUTPUT, GPIO_PULLDOWN_ENABLE = 1, GPIO_PULLUP_ENABLE = 1 };
esp_err_t gpio_config(const gpio_config_t* c);
esp_err_t gpio_set_level(int pin, int level);
int       gpio_get_level(int pin);

typedef struct {
    int mosi_io_num, miso_io_num, sclk_io_num, quadwp_io_num, quadhd_io_num, max_transfer_sz;
} spi_bus_config_t;
typedef struct {
    int clock_speed_hz, mode, spics_io_num, queue_size, flags;
} spi_device_interface_config_t;
typedef struct {
    size_t      length;
    const void* tx_buffer;
} spi_transaction_t;
typedef int* spi_device_handle_t;
enum { SPI2_HOST = 1, SPI3_HOST, SPI_DMA_CH_AUTO, SPI_DEVICE_HALFDUPLEX = 16, SPI_DEVICE_3WIRE = 4 };
esp_err_t spi_bus_initialize(int host, const spi_bus_config_t* c, int dma);
esp_err_t spi_bus_add_device(int host, const spi_device_interface_config_t* c, spi_device_handle_t* h);
esp_err_t spi_device_polling_transmit(spi_device_handle_t h, spi_transaction_t* t);

typedef struct {
    int i2c_port, sda_io_num, scl_io_num, clk_source, glitch_ignore_cnt;
    struct {
        bool enable_internal_pullup;
    } flags;
} i2c_master_bus_config_t;
typedef struct {
    int dev_addr_length, device_address, scl_speed_hz;
} i2c_device_config_t;
typedef int* i2c_master_bus_handle_t;
typedef int* i2c_master_dev_handle_t;
enum { I2C_NUM_0, I2C_CLK_SRC_DEFAULT = 0, I2C_ADDR_BIT_LEN_7 = 0 };
esp_err_t i2c_new_master_bus(const i2c_master_bus_config_t* c, i2c_master_bus_handle_t* h);
esp_err_t i2c_master_bus_add_device(i2c_master_bus_handle_t b, const i2c_device_config_t* c, i2c_master_dev_handle_t* h);
esp_err_t i2c_master_transmit(i2c_master_dev_handle_t h, const uint8_t* d, size_t n, int ms);
esp_err_t i2c_master_transmit_receive(i2c_master_dev_handle_t h, const uint8_t* d, size_t n, uint8_t* in, size_t m, int ms);
