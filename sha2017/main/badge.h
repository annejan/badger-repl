// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The SHA2017 badge. Pins and registers: the firmware of 2018 and the datasheets of
// the panel (DEPG0290B01, SSD1675) and of the MPR121. Never run on a badge yet.

#pragma once

#include <stdbool.h>

#define PIN_INK_CLK   18
#define PIN_INK_MOSI  5
#define PIN_INK_CS    19
#define PIN_INK_DC    21
#define PIN_INK_RESET 23
#define PIN_INK_BUSY  22
#define PIN_LEDS      32
#define PIN_SDA       26
#define PIN_SCL       27
#define PIN_WIRE      33  // expansion port X3, pin 3: the Tanmatsu conducts
#define PIN_WIRE_BACK 16  // X3, pin 4: what we answer. All badges share that wire: only ever pulled low
#define PIN_FLASH     0  // the button next to the USB plug

void ink_start(void);
bool ink_lost(void);  // the panel stayed busy for far too long
void lamps_start(void);
bool touch_start(void);  // false: no MPR121, so no touch, no motor and no lights
int  touch_read(void);   // a bit for each of A B start select down right up left; -1: no answer
