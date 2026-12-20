// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The six lights, through an SPI port: four of its bits make one of theirs, at 3.2 MHz

#include <string.h>

#include "badge.h"
#include "driver/spi_master.h"
#include "esp_attr.h"
#include "esp_check.h"
#include "plat.h"
#include "sdkconfig.h"

static spi_device_handle_t spi;

void lamps_start(void) {
    const spi_bus_config_t bus = {.mosi_io_num = PIN_LEDS, .miso_io_num = -1, .sclk_io_num = -1, .quadwp_io_num = -1, .quadhd_io_num = -1};
    const spi_device_interface_config_t dev = {.clock_speed_hz = 3200000, .mode = 0, .spics_io_num = -1, .queue_size = 1};
    ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO));
    ESP_ERROR_CHECK(spi_bus_add_device(SPI2_HOST, &dev, &spi));
}

void leds_set(const uint8_t rgbw[LEDS][4]) {
    static const uint8_t    two[4] = {0x11, 0x13, 0x31, 0x33};
    static DMA_ATTR uint8_t wire[32 + LEDS * 4 * 4 + 4];  // 80 us of silence first
    static uint8_t          last[LEDS][4] = {{1}};
    if (!spi || !memcmp(last, rgbw, sizeof(last))) return;
    memcpy(last, rgbw, sizeof(last));
    size_t n = 32;
    for (int i = 0; i < LEDS; i++) {
        uint8_t grbw[4] = {rgbw[i][1], rgbw[i][0], rgbw[i][2], rgbw[i][3]};
#if CONFIG_SHA_LEDS_RGB
        for (int k = 0; k < 3; k++) grbw[k] = (uint8_t)(grbw[k] + grbw[3] / 2 > 255 ? 255 : grbw[k] + grbw[3] / 2);
        const int colours = 3;
#else
        const int colours = 4;
#endif
        for (int k = 0; k < colours; k++)
            for (int s = 6; s >= 0; s -= 2) wire[n++] = two[grbw[k] >> s & 3];
    }
    spi_transaction_t t = {.length = n * 8, .tx_buffer = wire};
    spi_device_polling_transmit(spi, &t);  // a lost one does no harm
}
