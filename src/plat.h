// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// What the desktop and the badge each bring along. Made in desktop/main.c and
// main/main.c.

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// The few functions that draw most pixels: on the badge in its own RAM, as code from flash is slow
// to fetch once the cache is full of pictures
#ifdef ESP_PLATFORM
#include "esp_attr.h"
#define PLAT_HOT IRAM_ATTR __attribute__((noinline))
#else
#define PLAT_HOT
#endif

void*    plat_alloc(size_t size);  // big and zeroed: PSRAM on the badge
uint32_t plat_ms(void);
void     plat_sleep_ms(uint32_t ms);
void     plat_log(const char* text, size_t len);  // what is typed and printed, for a test
void     plat_lock(void);  // one lock for everything the two threads share; not recursive
void     plat_unlock(void);
void     plat_thread(void (*run)(void), size_t stack);  // MicroPython's
bool     plat_tilt(int* lean);  // how far the right side hangs down, -8 to 8; false: nothing here can tell. Main thread
void     plat_exit(void);
// to = from times keep/256, a picture of w by h in RGB565; false: do it yourself. The badge's PPA
bool     plat_fade(uint16_t* to, const uint16_t* from, int w, int h, unsigned keep);  // exit(): soon, from the main thread; returns
