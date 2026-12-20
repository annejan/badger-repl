// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The badge's own drivers (main/ink.c, lamps.c, touch.c) with the whole story, on a
// PC: an SSD1675, six SK6812 and an MPR121 that only know what their datasheets say
// and complain about the rest. It proves the order of the commands, not the voltages.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "badge.h"
#include "esp_timer.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/spi_master.h"
#include "freertos/task.h"
#include "part.h"
#include "plat.h"

static int64_t us = 1000000;
static int     fails;
void bad(const char* what) {
    if (++fails < 20) printf("FAIL at %.2f s: %s\n", (double)us / 1e6, what);
}
int64_t esp_timer_get_time(void) { return us += 2; }
void    vTaskDelay(unsigned ms) { us += ms * 1000LL; }
void*   plat_alloc(size_t size) { return calloc(1, size); }
void    say(const char* line) { printf("%7.2f  %s\n", (double)us / 1e6, line); }

// ---- the pins and the panel

static int      level[40], host[2];
static uint8_t  ram[2][INK_BYTES], lut[70], reg[256][8];
static size_t   got[256];
static int      cmd = -1;
static size_t   to;
static int64_t  ready_at;
static bool     asleep = true, volts;
static int      updates, sleeps;
static bool     dead;  // nobody answers

static bool panel_busy(void) { return dead || asleep || us < ready_at; }
esp_err_t gpio_config(const gpio_config_t* c) { return c->pin_bit_mask ? ESP_OK : ESP_FAIL; }
esp_err_t gpio_set_level(int pin, int v) {
    if (pin == PIN_INK_RESET && v && !level[pin]) asleep = volts = false, cmd = -1, memset(got, 0, sizeof(got)), ready_at = us + 1000;
    level[pin] = v;
    return ESP_OK;
}
int gpio_get_level(int pin) { return pin == PIN_INK_BUSY ? panel_busy() : level[pin]; }

static void start(void) {
    const uint8_t stages = reg[0x22][0];
    int           frames = 0;
    for (int g = 0; g < 7; g++)
        for (int p = 0; p < 4; p++) frames += lut[35 + g * 5 + p] * (lut[35 + g * 5 + 4] + 1);
    if (stages & 0x04) {
        if (got[0x32] != 70) bad("no 70 bytes of waveform");
        if (got[0x24] != INK_BYTES || got[0x26] != INK_BYTES) bad("a memory is not full");
        if (got[0x03] != 1 || got[0x04] != 3 || got[0x2C] != 1 || got[0x3A] != 1 || got[0x3B] != 1 || got[0x01] != 3) bad("the voltages or times are not set");
        if (!(stages & 0x40) && !volts) bad("a picture without voltage");
        ready_at = us + frames * 20000LL, updates++;
    } else ready_at = us + 20000;
    if (stages & 0x40) volts = true;
    if (stages & 0x02) volts = false;
    got[0x24] = got[0x26] = got[0x32] = 0;
}
static void panel(const uint8_t* d, size_t n) {
    if (panel_busy()) {
        if (!dead) bad("a command while it is busy or asleep");
        return;
    }
    if (!level[PIN_INK_DC]) {
        if (n != 1) bad("more than one command byte");
        cmd = d[0], got[cmd] = 0;
        if (cmd == 0x12) ready_at = us + 1000;
        if (cmd == 0x20) start();
        return;
    }
    for (size_t i = 0; i < n; i++) {
        if (cmd == 0x24 || cmd == 0x26) {
            if (to < INK_BYTES) ram[cmd == 0x26][to++] = d[i];
            else bad("past the end of a memory");
        } else if (cmd == 0x32 && got[cmd] < 70) lut[got[cmd]] = d[i];
        else if (got[cmd] < 8) reg[cmd][got[cmd]] = d[i];
        got[cmd]++;
    }
    if (cmd == 0x4F) to = 0;
    if (cmd == 0x10 && d[0] == 1) {
        if (volts) bad("asleep with its voltages on");
        asleep = true, sleeps++;
    }
}

// ---- the lights: what the wire says

static uint8_t seen[LEDS][4];
static bool    power, motor;
static void lights(const uint8_t* d, size_t n) {
    int bits = 0;
    memset(seen, 0, sizeof(seen));
    for (size_t i = 32; i < n; i++)
        for (int s = 4; s >= 0; s -= 4, bits++) {
            const int four = d[i] >> s & 15;
            if (four != 1 && four != 3) bad("not a bit for a light");
            if (bits < LEDS * 32 && four == 3) seen[bits / 32][bits / 8 % 4] |= (uint8_t)(0x80 >> bits % 8);
        }
    for (size_t i = 0; i < 32; i++)
        if (d[i]) bad("no silence before the lights");
    if (bits != LEDS * 32) bad("not 192 bits for the lights");
}
esp_err_t spi_bus_initialize(int h, const spi_bus_config_t* c, int dma) { return (h == SPI2_HOST ? c->mosi_io_num == 32 : c->mosi_io_num == 5 && c->sclk_io_num == 18) && dma ? ESP_OK : ESP_FAIL; }
esp_err_t spi_bus_add_device(int h, const spi_device_interface_config_t* c, spi_device_handle_t* out) {
    *out = &host[h == SPI3_HOST];
    return c->clock_speed_hz == (h == SPI3_HOST ? 20000000 : 3200000) ? ESP_OK : ESP_FAIL;
}
esp_err_t spi_device_polling_transmit(spi_device_handle_t h, spi_transaction_t* t) {
    us += (int64_t)(t->length / (h == &host[1] ? 20 : 3) + 10);
    (h == &host[1] ? panel : lights)(t->tx_buffer, t->length / 8);
    return ESP_OK;
}

// ---- the MPR121; now and then a message gets lost

static uint8_t mpr[256];
static bool    lossy;
static int64_t hum_from;
static int     hums;
esp_err_t i2c_new_master_bus(const i2c_master_bus_config_t* c, i2c_master_bus_handle_t* h) { *h = host; return c->sda_io_num == 26 && c->scl_io_num == 27 ? ESP_OK : ESP_FAIL; }
esp_err_t i2c_master_bus_add_device(i2c_master_bus_handle_t b, const i2c_device_config_t* c, i2c_master_dev_handle_t* h) { *h = b; return c->device_address == 0x5A ? ESP_OK : ESP_FAIL; }
esp_err_t i2c_master_transmit(i2c_master_dev_handle_t h, const uint8_t* d, size_t n, int ms) {
    (void)h, (void)ms, us += 300;
    if (n != 2) bad("not a register and a value");
    if (lossy && rand() % 4 == 0) return ESP_FAIL;
    if (d[0] == 0x80) memset(mpr, 0, sizeof(mpr));
    else if (d[0] == 0x78) mpr[0x75] |= d[1];
    else if (d[0] == 0x79) mpr[0x75] &= (uint8_t)~d[1];
    else mpr[d[0]] = d[1];
    const int  out = mpr[0x75] & mpr[0x76] & mpr[0x77];
    const bool on = out & 0x10;
    if (on && !motor) hum_from = us, hums++;
    if (!on && motor && us - hum_from > 1500000) bad("the motor went on too long");
    motor = on, power = out & 0x40;
    return ESP_OK;
}
esp_err_t i2c_master_transmit_receive(i2c_master_dev_handle_t h, const uint8_t* d, size_t n, uint8_t* in, size_t m, int ms) {
    (void)h, (void)n, (void)ms, us += 500;
    for (size_t i = 0; i < m; i++) in[i] = mpr[d[0] + i];
    return ESP_OK;
}

static void run(int seconds) {
    const int64_t end = us + seconds * 1000000LL;
    int held = 0;
    while (us < end) {
        const int t = touch_read();
        if (t > 0 && !held) part_touch();
        held = t > 0;
        part_tick((unsigned)(us / 1000)), vTaskDelay(4);
        if (motor && us - hum_from > 1500000) bad("the motor does not stop"), hum_from = us;
    }
}
static void tell(const char* line) {
    event_t e;
    if (words_line(line, &e)) part_event(&e);
}

int main(void) {
    mpr[0x75] = mpr[0x76] = mpr[0x77] = 0x10;  // it hums: the badge fell over with the motor on
    if (!touch_start()) bad("no MPR121");
    if (motor || !power) bad("after the start the motor is on, or the lights have no power");
    lamps_start(), ink_start();

    // a picture arrives bit for bit, and the wave with it
    static uint8_t a[INK_BYTES], b[INK_BYTES], want[70];
    static const wave_t w[] = {{3, 0x1B}, {2, 0xE4}, {0, 0}};
    for (int i = 0; i < INK_BYTES; i++) a[i] = (uint8_t)rand(), b[i] = (uint8_t)rand();
    ink_update(a, b, w, 0), wave_lut(w, 0, want);
    if (memcmp(ram[0], b, INK_BYTES) || memcmp(ram[1], a, INK_BYTES) || memcmp(lut, want, 70)) bad("the panel got something else");
    if (!ink_busy()) bad("it should be busy");
    vTaskDelay(200);
    if (ink_busy()) bad("it should be free");
    const uint8_t c[LEDS][4] = {{255, 0, 0, 0}, {0, 255, 0, 0}, {0, 0, 255, 0}, {0, 0, 0, 255}, {1, 2, 3, 4}, {0x5A, 0xA5, 0x3C, 0xC3}};
    leds_set(c);
    for (int i = 0; i < LEDS; i++)
        if (seen[i][0] != c[i][1] || seen[i][1] != c[i][0] || seen[i][2] != c[i][2] || seen[i][3] != c[i][3]) bad("a light has another colour");
    ink_rest();

    part_start(), run(2);
    const int none = updates;
    lossy = true;
    mpr[0x00] = 0x01, run(1), mpr[0x00] = 0;  // a finger on A
    run(95);
    if (strcmp(part_scene(), "kept") || !part_resting()) bad("the story did not come to its end");
    if (!asleep || motor) bad("at the end the panel is awake, or the motor is on");
    for (int i = 0; i < LEDS; i++)
        for (int k = 0; k < 4; k++)
            if (seen[i][k]) bad("at the end a light is on"), i = LEDS - 1;
    printf("%d updates, %d times to sleep, the motor %d times\n", updates - none, sleeps, hums);

    // one frame at a time, as fast as it goes
    tell("burrow"), run(3);
    const int from = updates;
    run(5);
    printf("%d pictures a second\n", (updates - from) / 5);
    if (updates - from < 150) bad("that is too slow");
    run(60);
    if (!asleep || !part_resting()) bad("he does not come to rest");

    dead = true;  // the cable of the panel comes off
    tell("sleep"), run(30);
    if (!ink_lost()) bad("nobody saw that the panel is gone");
    printf("%s\n", fails ? "FAILED" : "ok");
    return fails != 0;
}
