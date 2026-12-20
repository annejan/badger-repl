// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT

#include <string.h>

#include "badge.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_attr.h"
#include "esp_check.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "plat.h"
#include "sdkconfig.h"

static spi_device_handle_t spi;
static enum { SLEEPING, AWAKE, GOING } state;  // GOING: the voltages go off, then it sleeps
static int64_t since;                          // us: when the last command that takes time was given
static bool    lost;

static void send(int dc, const uint8_t* data, size_t n) {
    static DMA_ATTR uint8_t wire[INK_BYTES];  // the driver wants memory that its DMA can read
    memcpy(wire, data, n);
    gpio_set_level(PIN_INK_DC, dc);
    spi_transaction_t t = {.length = n * 8, .tx_buffer = wire};
    ESP_ERROR_CHECK(spi_device_polling_transmit(spi, &t));
}
static void command(uint8_t c, const uint8_t* data, size_t n) {
    send(0, &c, 1);
    if (n) send(1, data, n);
}
#define COMMAND(c, ...) command(c, (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}))

static bool pin_busy(void) {
    const int64_t age = esp_timer_get_time() - since;
    if (age < 1000) return true;  // it needs a moment to say so
    if (!gpio_get_level(PIN_INK_BUSY)) return false;
    if (age > 8 * 1000 * 1000) lost = true;
    return !lost;
}
static void wait_ready(void) {
    for (int i = 0; i < 500 && gpio_get_level(PIN_INK_BUSY); i++) vTaskDelay(1);
}
static void go(uint8_t stages) {  // 80 clock, 40 voltages on, 04 the picture, 02 voltages off, 01 clock off
    COMMAND(0x22, stages);
    command(0x20, NULL, 0);
    since = esp_timer_get_time();
}

static void wake(void) {  // about 25 ms
    gpio_set_level(PIN_INK_RESET, 0), vTaskDelay(pdMS_TO_TICKS(10));
    gpio_set_level(PIN_INK_RESET, 1), vTaskDelay(pdMS_TO_TICKS(10));
    wait_ready();
    command(0x12, NULL, 0);  // software reset
    vTaskDelay(pdMS_TO_TICKS(2));
    wait_ready();
    COMMAND(0x74, 0x54);                    // analog block control
    COMMAND(0x7E, 0x3B);                    // digital block control
    COMMAND(0x01, 0x27, 0x01, 0x00);        // 296 lines
    COMMAND(0x11, 0x03);                    // x and y both count up
    COMMAND(0x44, 0x00, 0x0F);              // 16 bytes in a line
    COMMAND(0x45, 0x00, 0x00, 0x27, 0x01);  // lines 0 to 295
    COMMAND(0x3C, 0x01);                    // the border: as a pixel that becomes white
    COMMAND(0x2C, 0x26);                    // VCOM
    COMMAND(0x03, 0x17);                    // gate 20 V
    COMMAND(0x04, 0x41, 0x00, 0x32);        // source +15 V and -15 V
    COMMAND(0x3A, 26);                      // 26 lines of pause: a frame is 322 lines
    COMMAND(0x3B, 0x08);                    // 62 us for a line
    state = AWAKE;
}

void ink_start(void) {
    gpio_config_t out = {.pin_bit_mask = 1ULL << PIN_INK_DC | 1ULL << PIN_INK_RESET, .mode = GPIO_MODE_OUTPUT};
    gpio_config_t in = {.pin_bit_mask = 1ULL << PIN_INK_BUSY, .mode = GPIO_MODE_INPUT, .pull_down_en = GPIO_PULLDOWN_ENABLE};
    gpio_set_level(PIN_INK_RESET, 1);
    ESP_ERROR_CHECK(gpio_config(&out));
    gpio_set_level(PIN_INK_RESET, 1);
    ESP_ERROR_CHECK(gpio_config(&in));
    const spi_bus_config_t bus = {.mosi_io_num = PIN_INK_MOSI, .miso_io_num = -1, .sclk_io_num = PIN_INK_CLK, .quadwp_io_num = -1, .quadhd_io_num = -1, .max_transfer_sz = INK_BYTES};
    const spi_device_interface_config_t dev = {.clock_speed_hz = 20 * 1000 * 1000, .mode = 0, .spics_io_num = PIN_INK_CS, .queue_size = 1, .flags = SPI_DEVICE_HALFDUPLEX | SPI_DEVICE_3WIRE};
    ESP_ERROR_CHECK(spi_bus_initialize(SPI3_HOST, &bus, SPI_DMA_CH_AUTO));
    ESP_ERROR_CHECK(spi_bus_add_device(SPI3_HOST, &dev, &spi));
    state = SLEEPING;  // it is not touched before the first picture
}
bool ink_lost(void) { return lost; }

bool ink_busy(void) {
    if (state == SLEEPING) return false;  // its pin says busy all the time then
    if (pin_busy()) return true;
    if (state == GOING) COMMAND(0x10, 0x01), state = SLEEPING;  // only the reset wakes it
    return false;
}

void ink_update(const uint8_t a[INK_BYTES], const uint8_t b[INK_BYTES], const wave_t* w, int flags) {
    uint8_t lut[WAVE_LUT];
    if (lost || wave_lut(w, flags, lut) < 0) return;
    if (state != AWAKE) wake();
    command(0x32, lut, sizeof(lut));
    COMMAND(0x4E, 0), COMMAND(0x4F, 0, 0);
    command(0x24, b, INK_BYTES);
    COMMAND(0x4E, 0), COMMAND(0x4F, 0, 0);
    command(0x26, a, INK_BYTES);
#if CONFIG_SHA_INK_CAREFUL
    go(0xC7);
#else
    go(0xC4);
#endif
}
void ink_rest(void) {
    if (state != AWAKE) return;
    // the part calls this right after an update or long after it: the picture first
    for (int i = 0; i < 4000 && pin_busy(); i++) vTaskDelay(1);
    go(0x03), state = GOING;
}
