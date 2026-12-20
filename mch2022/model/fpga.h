// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// What the FPGA does, in C: fpga/ must do the same, bit for bit.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "../common/fpga_wire.h"

typedef struct {
    uint8_t  grain[256][320];
    uint8_t  overlay[256][320];
    uint16_t colours[4096];
    uint8_t  reg[REGISTERS];
    uint16_t luck;
    unsigned passes;
    uint8_t  shape[SHAPE];
} model_t;

void     model_init(model_t* m);
void     model_get(model_t* m, const uint8_t* bytes, size_t n);  // one transaction
void     model_move(model_t* m);                                  // the passes of one picture
uint16_t model_pixel(const model_t* m, int x, int y);
void     model_window(const model_t* m, uint8_t* to);             // WINDOW * WINDOW / 2 bytes
