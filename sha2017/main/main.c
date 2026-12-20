// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The part of ">>> badger" for the SHA2017 badge. It listens on its USB serial port
// (115200, see part/words.h), and at a touch it plays alone. After a start it draws
// nothing: the picture from before the power went is part of the story.

#include <assert.h>
#include <string.h>

#include "badge.h"
#include "driver/gpio.h"
#include "driver/uart.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "line.h"
#include "part.h"
#include "plat.h"

void* plat_alloc(size_t size) {
    void* p = heap_caps_calloc(1, size, MALLOC_CAP_8BIT);
    assert(p);
    return p;
}
void say(const char* line) {
    uart_write_bytes(UART_NUM_0, line, strlen(line));
    uart_write_bytes(UART_NUM_0, "\r\n", 2);
}

// Two panels were built in. The badge's own firmware wrote down which: 1 is the
// GDEH029A1, another controller, for which our waves are wrong
static bool other_panel(void) {
    static const char* const space[] = {"system", "badge"};
    uint8_t type = 0;
    if (nvs_flash_init() != ESP_OK) return false;  // an empty one: take the usual panel
    for (int i = 0; i < 2 && !type; i++) {
        nvs_handle_t h;
        if (nvs_open(space[i], NVS_READONLY, &h) != ESP_OK) continue;
        if (nvs_get_u8(h, "eink.dev.type", &type) != ESP_OK) type = 0;
        nvs_close(h);
    }
    return type == 1;
}

void app_main(void) {
    const uart_config_t cable = {.baud_rate = 115200, .data_bits = UART_DATA_8_BITS, .parity = UART_PARITY_DISABLE, .stop_bits = UART_STOP_BITS_1, .flow_ctrl = UART_HW_FLOWCTRL_DISABLE, .source_clk = UART_SCLK_DEFAULT};
    ESP_ERROR_CHECK(uart_driver_install(UART_NUM_0, 2048, 1024, 0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(UART_NUM_0, &cable));
    // the Tanmatsu's wire, on the expansion port: X3 pin 3. Pulled up: without a wire it is quiet
    ESP_ERROR_CHECK(uart_driver_install(UART_NUM_1, 512, 0, 0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(UART_NUM_1, &cable));
    ESP_ERROR_CHECK(uart_set_pin(UART_NUM_1, PIN_WIRE_BACK, PIN_WIRE, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
    ESP_ERROR_CHECK(gpio_set_pull_mode(PIN_WIRE, GPIO_PULLUP_ONLY));
    ESP_ERROR_CHECK(gpio_od_enable(PIN_WIRE_BACK));
    gpio_config_t button = {.pin_bit_mask = 1ULL << PIN_FLASH, .mode = GPIO_MODE_INPUT, .pull_up_en = GPIO_PULLUP_ENABLE};
    ESP_ERROR_CHECK(gpio_config(&button));

    const bool fingers = touch_start();
    if (!fingers) say("no mpr121: no touch, motor or lights");
    lamps_start();
    if (other_panel()) {
        say("the panel is a GDEH029A1: not for this program");
        for (;;) vTaskDelay(1000);
    }
    ink_start();
    part_start();

    static words_t words;
    int            before = 0xFF;  // what is touched when it starts does not count
    unsigned       looked = 0;
    bool           told = false;
    for (;;) {
        const unsigned now = (unsigned)(esp_timer_get_time() / 1000);
        uint8_t        in[64];
        const int      n = uart_read_bytes(UART_NUM_0, in, sizeof(in), 0);
        event_t        e;
        for (int i = 0; i < n; i++)
            if (words_byte(&words, (char)in[i], &e)) part_event(&e);
        const int m = uart_read_bytes(UART_NUM_1, in, sizeof(in), 0);
        for (int i = 0; i < m; i++) {
            uint8_t reply[LINE_SIZE];
            part_wire(in[i]);
            if (part_answer(reply) > 0) uart_write_bytes(UART_NUM_1, reply, sizeof(reply));
        }
        if (now - looked >= 30) {
            looked = now;
            const int t = touch_read(), held = (t < 0 ? 0 : t) | (gpio_get_level(PIN_FLASH) ? 0 : 0x100);
            // an arrow that the part wants is no start button
            if (!part_pad(held >> 4 & 15) && held & ~before) part_touch();
            before = held;
        }
        part_tick(now);
        if (ink_lost() && !told) told = true, say("the panel does not answer");
        vTaskDelay(pdMS_TO_TICKS(1));
    }
}
