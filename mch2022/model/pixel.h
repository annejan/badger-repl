// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
// The model of the FPGA: what fpga/wind.v must do, bit for bit.
#pragma once
#include <stdint.h>
#include "../common/kite.h"
#define T 128  // the tables' side

extern uint8_t tables[2][T][T];  // the turn of a spiral, 256 is once around; the kite, 3 bits
extern int8_t  wave[2][256];     // the bend of the wind, sideways and down

void     make_tables(void);
uint16_t pixel(const uint8_t* packet, int x, int y);  // rgb565
uint16_t test_card(int x, int y);                     // before the first packet
