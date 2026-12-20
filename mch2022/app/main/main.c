// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
// The MCH2022 badge: the kite in golden wind. The FPGA makes the picture; here are the
// wind, the line, the tail and the beat, and the five lights of the real kite.
// When it does not start: 1 red light: the RP2040 does not answer, 2: the FPGA does not.
#include <string.h>
#include "bsp/device.h"
#include "bsp/input.h"
#include "bsp/led.h"
#include "bsp/mch2022.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "fpga.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "kite.h"
#include "line.h"
#include "soc/rtc_cntl_reg.h"

static const char* TAG = "kite";
extern const uint8_t bitstream_start[] asm("_binary_kite_bin_start"), bitstream_end[] asm("_binary_kite_bin_end");
extern const uint8_t tables_start[] asm("_binary_tables_bin_start"), tables_end[] asm("_binary_tables_bin_end");
static QueueHandle_t keys;
static RP2040        rp2040;

static void go_home(void) {
    bsp_led_clear();
    fpga_stop(&rp2040);
    REG_WRITE(RTC_CNTL_STORE0_REG, 0);  // the old launcher (2.0.9) reads here which app to start
    bsp_device_restart_to_launcher();
}
static void look_for_home(TickType_t wait) {
    bsp_input_event_t e;
    while (keys && xQueueReceive(keys, &e, wait) == pdTRUE) {
        wait = 0;
        if (e.type == INPUT_EVENT_TYPE_NAVIGATION && e.args_navigation.state && e.args_navigation.key == BSP_INPUT_NAVIGATION_KEY_HOME) go_home();
    }
}
static void failed(int lights, const char* why) {
    ESP_LOGE(TAG, "%s", why);
    uint8_t rgb[15] = {0};
    for (int i = 0; i < lights; i++) rgb[i * 3] = 40;
    bsp_led_write(rgb, sizeof(rgb));
    for (int s = 0; keys || s < 10; s++) {  // without keys: home by itself
        look_for_home(pdMS_TO_TICKS(1000));
        if (!keys) vTaskDelay(pdMS_TO_TICKS(1000));
    }
    go_home();
}
static void lights(const kite_t* k) {
    // Where the strip's lights are in the kite: low left, middle, left, top, low right
    static const uint8_t place[5] = {3, 4, 0, 1, 2};
    uint8_t              rgb[15];
    for (int i = 0; i < 5; i++) {  // golden on the beat, a little purple in between
        const int on = k->light[place[i]];
        rgb[i * 3] = (uint8_t)(3 + on / 4), rgb[i * 3 + 1] = (uint8_t)(on / 7), rgb[i * 3 + 2] = (uint8_t)(on < 40 ? 5 : 1);
    }
    bsp_led_write(rgb, sizeof(rgb));
}
static void send_tables(uint8_t* buffer) {
    const size_t size = (size_t)(tables_end - tables_start), part = 4096;
    for (size_t at = 0; at < size; at += part) {
        buffer[0] = KITE_TABLE, buffer[1] = (uint8_t)(at >> 8), buffer[2] = (uint8_t)at;
        memcpy(buffer + 3, tables_start + at, part);
        ESP_ERROR_CHECK_WITHOUT_ABORT(fpga_send(buffer, part + 3));
    }
}
// The conductor, if there is one: its beat, and what falls there is a gust here
static void listen(kite_t* kite, line_t* line, double now) {
    static int     state = -1, count = -1;
    static double  began;
    uint8_t        heard[FPGA_HEARD];
    if (fpga_heard(heard) != ESP_OK || heard[0] != KITE_ID) return;
    int more = count < 0 ? 0 : (uint8_t)(heard[1] - count);
    if (more > 16) more = 16;
    count = heard[1];
    for (int i = 16 - more; i < 16; i++) {
        const int event = line_byte(line, heard[2 + i], now);
        if (event) {
            ESP_LOGI(TAG, "the conductor: event %d", event);
            const double gust = event == LINE_SLAM ? 1 : event == LINE_DROP ? .8 : .35;
            if (gust > kite->gust) kite->gust = gust;
        }
    }
    const int was = state;
    state = line_now(line, now, &kite->beat);
    if (state == LINE_ALONE) kite->beat = now * 124 / 60;
    if (state == LINE_REST) kite->beat = KITE_QUIET;
    if (state != was) {
        static const char* const name[] = {"alone", "no music", "music"};
        ESP_LOGI(TAG, "the conductor: %s; after %.1f s, %u messages, %u bytes that were none", name[state], now - began, line->good, line->bad);
        began = now;
    }
}
void app_main(void) {
    const bsp_configuration_t config = {0};
    const esp_err_t           res = bsp_device_initialize(&config);
    if (res != ESP_OK) ESP_LOGW(TAG, "a part of the badge did not start: %s", esp_err_to_name(res));
    bsp_input_get_queue(&keys);
    if (bsp_mch2022_coprocessor_get_handle(&rp2040) != ESP_OK) failed(1, "the RP2040 does not answer");
    if (fpga_start(&rp2040, bitstream_start, (size_t)(bitstream_end - bitstream_start), KITE_ID) != ESP_OK) failed(2, "the FPGA does not answer");
    uint8_t* buffer = heap_caps_malloc(4096 + 4, MALLOC_CAP_DMA);
    assert(buffer);
    send_tables(buffer);
    fpga_take_screen();

    kite_t  kite = {0};
    line_t  line = {0};
    int64_t start = esp_timer_get_time(), before = start, report = start;
    int     pictures = 0, late = 0;
    int64_t busy = 0;
    buffer[0] = KITE_COMMAND;
    while (true) {
        const int64_t now = esp_timer_get_time();
        listen(&kite, &line, (double)(now - start) / 1e6);
        kite_picture(&kite, (double)(now - start) / 1e6, (double)(now - before) / 1e6, buffer + 1);
        lights(&kite);
        before = now;
        busy += esp_timer_get_time() - now;
        while (!fpga_hungry() && esp_timer_get_time() - now < 100000) vTaskDelay(1);
        late += !fpga_hungry();  // more than 100 ms: send it all the same
        ESP_ERROR_CHECK_WITHOUT_ABORT(fpga_send(buffer, KITE_PACKET + 1));
        look_for_home(0);
        vTaskDelay(1);
        pictures++;
        if (now - report > 5000000) {
            ESP_LOGI(TAG, "%.1f pictures a second, %d us each, %d without an answer; %u messages, %.0f bpm", pictures * 1e6 / (double)(now - report), (int)(busy / pictures), late, line.good,
                     line.bpm);
            report = now, pictures = late = 0, busy = 0;
        }
    }
}
