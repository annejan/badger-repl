// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
// The MCH2022 badge: our badger digs through the camp, down to what lies under it. The FPGA
// moves the grains and makes the picture; here are the badger, the story and the five lights.
// When it does not start: 1 red light: the RP2040 does not answer, 2: the FPGA does not.
#include <math.h>
#include <string.h>
#include "bsp/device.h"
#include "bsp/input.h"
#include "bsp/led.h"
#include "bsp/mch2022.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_rom_serial_output.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "fpga.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "grains.h"
#include "line.h"
#include "noise.h"
#include "plat.h"
#include "soc/rtc_cntl_reg.h"
#include "speaker.h"
#include "story.h"

static const char* TAG = "badger";
extern const uint8_t bitstream_start[] asm("_binary_ground_bin_start"), bitstream_end[] asm("_binary_ground_bin_end");
static QueueHandle_t keys;
static RP2040        rp2040;

static void go_home(void) {
    speaker_stop();
    bsp_led_clear();
    fpga_stop(&rp2040);
    REG_WRITE(RTC_CNTL_STORE0_REG, 0);  // the old launcher (2.0.9) reads here which app to start
    bsp_device_restart_to_launcher();
}
static line_t wire;  // the Tanmatsu's, both ways
static void   pressed(void) {
    story_key(), line_report(&wire, LINE_TOUCHED, 0);
}
static void look_for_keys(TickType_t wait) {
    bsp_input_event_t e;
    uint8_t           c;
    while (esp_rom_output_rx_one_char(&c) == 0) {  // from the console, for a test without hands: a button, louder, softer
        if (c == 'k') pressed();
        else if (c == '+' || c == '-') speaker_louder(c == '+' ? 10 : -10);
    }
    while (keys && xQueueReceive(keys, &e, wait) == pdTRUE) {
        wait = 0;
        if (e.type != INPUT_EVENT_TYPE_NAVIGATION || !e.args_navigation.state) continue;
        if (e.args_navigation.key == BSP_INPUT_NAVIGATION_KEY_HOME) go_home();
        if (e.args_navigation.key == BSP_INPUT_NAVIGATION_KEY_UP) speaker_louder(10);
        else if (e.args_navigation.key == BSP_INPUT_NAVIGATION_KEY_DOWN) speaker_louder(-10);
        else pressed();
    }
}
static void failed(int lights, const char* why) {
    ESP_LOGE(TAG, "%s", why);
    uint8_t rgb[15] = {0};
    for (int i = 0; i < lights; i++) rgb[i * 3] = 40;
    bsp_led_write(rgb, sizeof(rgb));
    for (int s = 0; keys || s < 10; s++) {  // without keys: home by itself
        look_for_keys(pdMS_TO_TICKS(1000));
        if (!keys) vTaskDelay(pdMS_TO_TICKS(1000));
    }
    go_home();
}
// ---- What the shared code wants of a badge
static size_t inside = 40000;  // larger than that: in the slow memory outside
void*         plat_alloc(size_t size) {
    void* p = heap_caps_calloc(1, size, size > inside ? MALLOC_CAP_SPIRAM : MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (!p) p = heap_caps_calloc(1, size, MALLOC_CAP_SPIRAM);
    assert(p);
    return p;
}
static void out(const uint8_t* bytes, size_t n) {
    ESP_ERROR_CHECK_WITHOUT_ABORT(fpga_send(bytes, n));
}

// The conductor, if there is one: its beat, and what falls there is heard here. The beat, or -1
static bool   conducted;
static double listen(const uint8_t* heard, line_t* line, double now) {
    static int    state = -1, count = -1;
    static double began;
    int           more  = count < 0 ? 0 : (uint8_t)(heard[1] - count);
    double        beat  = -1;
    if (more > HEARD) more = HEARD;
    count = heard[1];
    for (int i = HEARD - more; i < HEARD; i++) {
        const int event = line_byte(line, heard[2 + i], now);
        uint8_t say[1 + LINE_SIZE] = {TO_MOUTH};
        line->state = (uint8_t)story_state();
        if (line_reply(line, LINE_MCH2022, say + 1) > 0) out(say, sizeof(say));
        if (event == 0 || event >= LINE_ANSWERED || (event >= LINE_TURN_OF && !(line->known >> LINE_MCH2022 & 1))) continue;  // he goes round only when they hear us
        ESP_LOGI(TAG, "the conductor: event %d", event);
        story_event(event);
    }
    const int was = state;
    state         = line_now(line, now, &beat);
    if (state == LINE_ALONE) beat = noise_beat();
    story_conductor(conducted = state != LINE_ALONE);
    if (state == LINE_REST) beat = -1;
    if (state != was) {
        static const char* const name[] = {"alone", "no music", "music"};
        ESP_LOGI(TAG, "the conductor: %s; after %.1f s, %u messages, %u bytes that were none", name[state], now - began, line->good, line->bad);
        began = now;
    }
    return beat;
}
// Nothing moves yet: what the FPGA says of the window must be what was sent
static void check_window(const uint8_t* answer, const picture_t* p) {
    const int y0 = -8;
    int       wrong = 0, of = 0;
    (void)p;
    for (int y = 0; y < WINDOW + y0; y++)  // the window is at the top, in the middle
        for (int x = 128; x < 128 + WINDOW; x++) {
            const uint8_t b = answer[2 + HEARD + (y & 63) * 32 + (x & 63) / 2];
            wrong += (x & 1 ? b & 15 : b >> 4) != (grains_row(y)[x] & 15), of++;
        }
    if (wrong) ESP_LOGE(TAG, "the window: %d of %d grains are wrong", wrong, of);
    else ESP_LOGI(TAG, "the window: all %d grains are right", of);
}
void app_main(void) {
    const bsp_configuration_t config = {0};
    const esp_err_t           res = bsp_device_initialize(&config);
    if (res != ESP_OK) ESP_LOGW(TAG, "a part of the badge did not start: %s", esp_err_to_name(res));
    bsp_input_get_queue(&keys);
    if (bsp_mch2022_coprocessor_get_handle(&rp2040) != ESP_OK) failed(1, "the RP2040 does not answer");
    int64_t t = esp_timer_get_time();
    story_init(), send_init(out), story_start();
    ESP_LOGI(TAG, "the ground took %d ms; free: %u inside, %u outside", (int)((esp_timer_get_time() - t) / 1000), (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    if (fpga_start(&rp2040, bitstream_start, (size_t)(bitstream_end - bitstream_start), FPGA_ID) != ESP_OK) failed(2, "the FPGA does not answer");
    const size_t size = (ANSWER + 3) & ~3;
    uint8_t*     answer = heap_caps_malloc(size, MALLOC_CAP_DMA);
    assert(answer);

    picture_t p = {.window_x = (WORLD_W / 2), .window_y = 0};  // still dark, and nothing moves
    send_all(0), send_picture(&p);
    send_all(0), send_picture(&p);  // again: the FPGA notes in its window what is written there, and now it knows where that is
    vTaskDelay(pdMS_TO_TICKS(2));
    ESP_ERROR_CHECK_WITHOUT_ABORT(fpga_read(answer, size));
    fpga_take_screen();
    check_window(answer, &p);

    inside = 20000;  // the echoes of 32 KB go outside: the drivers want some memory too
    if (speaker_start() != ESP_OK) ESP_LOGE(TAG, "no sound");
    ESP_LOGI(TAG, "free: %u inside", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
    const int64_t start = esp_timer_get_time();
    int64_t       report = start, reading = 0, thinking = 0, sending = 0, most = 0, before = start;
    int           pictures = 0, late = 0;
    while (true) {
        const int64_t now = esp_timer_get_time();
        if (fpga_read(answer, size) == ESP_OK && answer[0] == FPGA_ID) send_window(answer);
        else late++;
        const double  beat = listen(answer, &wire, (double)(now - start) / 1e6);
        const int64_t a = esp_timer_get_time();
        uint8_t       strip[15];
        if (!story_step(beat, &p, strip)) {
            story_start(), send_all(0);  // and the dark goes on until it is there
            continue;
        }
        noise_song(conducted ? 0 : story_song());  // one band at a time: then we only dig
        bsp_led_write(strip, sizeof(strip));
        if (now - start < 1500000) {  // the big light at the start: red, green, blue, half a second each, to see the pins are right
            const int c = (int)((now - start) / 500000);
            p.led[0] = p.led[1] = p.led[2] = 0, p.led[c] = 60;
        }
        look_for_keys(0);
        const int64_t b = esp_timer_get_time();
        while (!fpga_hungry() && esp_timer_get_time() - now < 100000) vTaskDelay(1);
        late += !fpga_hungry();  // more than 100 ms: send it all the same
        const int64_t c = esp_timer_get_time();
        send_picture(&p);
        const int64_t d = esp_timer_get_time();
        vTaskDelay(1);
        reading += a - now, thinking += b - a, sending += d - c, pictures++;
        if (now - before > most) most = now - before;
        before = now;
        if (now - report > 5000000) {
            ESP_LOGI(TAG, "%.1f pictures a second; %d us to read, %d to think, %d to send; the longest %d us; %d went wrong; %u messages, %.0f bpm", pictures * 1e6 / (double)(now - report),
                     (int)(reading / pictures), (int)(thinking / pictures), (int)(sending / pictures), (int)most, late, wire.good, wire.bpm);
            speaker_report();
            report = now, pictures = late = 0, reading = thinking = sending = most = 0;
        }
    }
}
