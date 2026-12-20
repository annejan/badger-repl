// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"
#include "rp2040.h"

// After bsp_device_initialize(): that starts the SPI bus.
// Loads the bitstream, checks that it runs (it answers with this id) and fills its tables.
esp_err_t fpga_start(RP2040* rp2040, const uint8_t* bitstream, size_t length, uint8_t id);
void      fpga_stop(RP2040* rp2040);
esp_err_t fpga_send(const uint8_t* bytes, size_t length);  // one transaction, at most 5 KB
#define   FPGA_HEARD 20
esp_err_t fpga_heard(uint8_t answer[FPGA_HEARD]);          // its id, how many bytes came over the wire modulo 256, the last 16 of them; 2 zeros
bool      fpga_hungry(void);                               // it wants a packet
// The screen: to the FPGA. There is no way back but a restart: the panel needs its setup again.
void      fpga_take_screen(void);
