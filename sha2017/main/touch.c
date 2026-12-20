// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The MPR121: eight places to touch, and as outputs the motor (ELE8) and the power
// of the lights (ELE10). Registers as the firmware of 2018 sets them.

#include "badge.h"
#include "driver/i2c_master.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "plat.h"

#define MOTOR 0x10
#define POWER 0x40

static i2c_master_dev_handle_t chip;
static bool                    there;

static bool put(uint8_t reg, uint8_t v) {
    const uint8_t both[2] = {reg, v};
    return i2c_master_transmit(chip, both, 2, 20) == ESP_OK;
}

bool touch_start(void) {
    static const uint8_t set[][2] = {
        {0x80, 0x63},                                            // reset: the motor stops, whatever happened before
        {0x2B, 0x01}, {0x2C, 0x01}, {0x2D, 0x0E}, {0x2E, 0x00},  // how the rest value follows
        {0x2F, 0x01}, {0x30, 0x05}, {0x31, 0x01}, {0x32, 0x00}, {0x33, 0x00}, {0x34, 0x00}, {0x35, 0x00},
        {0x5B, 0x00}, {0x5C, 0x10}, {0x5D, 0x20},
        {0x73, 0x00}, {0x74, 0x00}, {0x75, 0x00}, {0x76, MOTOR | POWER}, {0x77, MOTOR | POWER | 0x20},  // outputs, both off
    };
    const i2c_master_bus_config_t bus = {.i2c_port = I2C_NUM_0, .sda_io_num = PIN_SDA, .scl_io_num = PIN_SCL, .clk_source = I2C_CLK_SRC_DEFAULT, .glitch_ignore_cnt = 7, .flags.enable_internal_pullup = true};
    const i2c_device_config_t     dev = {.dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = 0x5A, .scl_speed_hz = 100000};
    i2c_master_bus_handle_t       port;
    if (i2c_new_master_bus(&bus, &port) != ESP_OK || i2c_master_bus_add_device(port, &dev, &chip) != ESP_OK) return false;
    for (size_t i = 0; i < sizeof(set) / sizeof(set[0]); i++) {
        if (!put(set[i][0], set[i][1])) return false;
        if (i == 0) vTaskDelay(pdMS_TO_TICKS(2));
    }
    for (uint8_t i = 0; i < 8; i++)
        if (!put(0x41 + 2 * i, 48) || !put(0x42 + 2 * i, 24)) return false;  // touched, let go
    there = put(0x5E, 0x88) && put(0x78, POWER);
    vTaskDelay(pdMS_TO_TICKS(5));
    return there;
}

int touch_read(void) {
    const uint8_t reg = 0;
    uint8_t       v[2];
    if (!there || i2c_master_transmit_receive(chip, &reg, 1, v, 2, 20) != ESP_OK) return -1;
    if (v[1] & 0x80) put(0x01, 0x80), put(0x5E, 0x88);  // it saw too much current and stopped: go on
    return v[0];
}

void motor_set(bool on) {  // is called all the time: a message that got lost is sent again
    static int is = -1;
    if (there && is != on) is = put(on ? 0x78 : 0x79, MOTOR) ? on : -1;
}
