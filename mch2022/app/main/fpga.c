// SPDX-FileCopyrightText: 2021 Nicolai Electronics
// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
// The iCE40 of the MCH2022 badge, beside badge-bsp. How to load it and how to give it the
// screen: from badgeteam/esp32-component-spi-ice40 and esp32-component-spi-ili9341 (both MIT).
#include "fpga.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

// docs.badge.team, MCH2022, pinout
#define PIN_CS        27
#define PIN_IRQ       39
#define PIN_LCD_RESET 25
#define PIN_LCD_MODE  26
#define PIN_LCD_CS    32
#define PIN_LCD_DC    33
#define PART          4096

static const char*         TAG = "fpga";
static spi_device_handle_t fast, slow;

static esp_err_t raw(spi_device_handle_t to, const uint8_t* bytes, size_t length, uint8_t* answer) {
    spi_transaction_t t = {.length = length * 8, .tx_buffer = bytes, .rx_buffer = answer};
    return spi_device_polling_transmit(to, &t);
}
static esp_err_t load(RP2040* rp2040, const uint8_t* bitstream, size_t length) {
    static const uint8_t zeros[20] = {0};
    // Reset with chip select low: then it waits for us to send
    gpio_set_level(PIN_CS, 1);
    ESP_RETURN_ON_ERROR(rp2040_set_fpga(rp2040, false), TAG, "reset on");
    vTaskDelay(pdMS_TO_TICKS(100));
    gpio_set_level(PIN_CS, 0);
    ESP_RETURN_ON_ERROR(rp2040_set_fpga(rp2040, true), TAG, "reset off");
    vTaskDelay(pdMS_TO_TICKS(100));  // the RP2040 does it a little later; the old BSP waits this long too
    gpio_set_level(PIN_CS, 1);
    ESP_RETURN_ON_ERROR(raw(fast, zeros, 1, NULL), TAG, "8 clocks");
    gpio_set_level(PIN_CS, 0);
    for (size_t at = 0; at < length; at += PART)
        ESP_RETURN_ON_ERROR(raw(fast, bitstream + at, length - at < PART ? length - at : PART, NULL), TAG, "bitstream");
    gpio_set_level(PIN_CS, 1);
    ESP_RETURN_ON_ERROR(raw(fast, zeros, sizeof(zeros), NULL), TAG, "160 clocks");
    vTaskDelay(pdMS_TO_TICKS(5));  // its clock starts
    return ESP_OK;
}
esp_err_t fpga_start(RP2040* rp2040, const uint8_t* bitstream, size_t length, uint8_t id) {
    const gpio_config_t out = {.pin_bit_mask = BIT64(PIN_CS), .mode = GPIO_MODE_OUTPUT};
    const gpio_config_t in  = {.pin_bit_mask = BIT64(PIN_IRQ), .mode = GPIO_MODE_INPUT};
    gpio_set_level(PIN_CS, 1);
    ESP_RETURN_ON_ERROR(gpio_config(&out), TAG, "chip select");
    ESP_RETURN_ON_ERROR(gpio_config(&in), TAG, "interrupt");
    if (!fast) {
        // We move chip select ourselves: it stays low for the whole bitstream
        spi_device_interface_config_t config = {.clock_speed_hz = 26666667, .spics_io_num = -1, .queue_size = 1, .flags = SPI_DEVICE_HALFDUPLEX};
        ESP_RETURN_ON_ERROR(spi_bus_add_device(SPI3_HOST, &config, &fast), TAG, "spi");
        config.clock_speed_hz = 13333333, config.flags = 0;
        ESP_RETURN_ON_ERROR(spi_bus_add_device(SPI3_HOST, &config, &slow), TAG, "slow spi");
    }
    ESP_RETURN_ON_ERROR(load(rp2040, bitstream, length), TAG, "load");
    WORD_ALIGNED_ATTR uint8_t ask[4] = {0}, answer[4] = {0};
    for (int i = 0; i < 2; i++) {  // its id comes first each time; then what it heard on the wire
        gpio_set_level(PIN_CS, 0);
        const esp_err_t res = raw(slow, ask, sizeof(ask), answer);
        gpio_set_level(PIN_CS, 1);
        ESP_RETURN_ON_ERROR(res, TAG, "ask");
        ESP_LOGI(TAG, "it answers %02x %02x %02x %02x", answer[0], answer[1], answer[2], answer[3]);
        if (answer[0] != id) return ESP_ERR_INVALID_RESPONSE;
    }
    return ESP_OK;
}
void fpga_stop(RP2040* rp2040) {
    rp2040_set_fpga(rp2040, false);
}
esp_err_t fpga_send(const uint8_t* bytes, size_t length) {
    gpio_set_level(PIN_CS, 0);
    const esp_err_t res = raw(fast, bytes, length, NULL);
    gpio_set_level(PIN_CS, 1);
    return res;
}
esp_err_t fpga_read(uint8_t* answer, size_t length) {
    static const uint8_t* zeros;
    if (!zeros) zeros = heap_caps_calloc(1, FPGA_READ_MOST, MALLOC_CAP_DMA);
    if (!zeros || length > FPGA_READ_MOST) return ESP_ERR_NO_MEM;
    gpio_set_level(PIN_CS, 0);
    const esp_err_t res = raw(slow, zeros, length, answer);
    gpio_set_level(PIN_CS, 1);
    return res;
}
bool fpga_hungry(void) {
    return !gpio_get_level(PIN_IRQ);
}
void fpga_take_screen(void) {
    // First let go of the wires that it will drive
    gpio_set_direction(PIN_LCD_RESET, GPIO_MODE_INPUT);
    gpio_set_direction(PIN_LCD_CS, GPIO_MODE_INPUT);
    gpio_set_direction(PIN_LCD_DC, GPIO_MODE_INPUT);
    gpio_set_level(PIN_LCD_MODE, 1);
}
