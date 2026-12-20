// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The sheet of paper: 296 x 128 in four tones, and what draws on it.

#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "plat.h"

typedef struct {
    int16_t x, y;  // 1/8 of a pixel
    uint8_t w;     // 1/16
} nib_t;
enum { PEN, WIPE, FILL };
typedef struct {
    uint8_t  kind, tone, big;  // big: only when it is drawn large
    uint16_t first, count;
} stroke_t;
typedef struct {
    uint16_t first, count;
} art_t;

typedef struct {  // a point: turned, scaled, moved
    float xx, xy, yx, yy, x, y, size;
} place_t;

extern uint8_t sheet[INK_H][INK_W];  // 0 white, 1 light, 2 middle, 3 black

place_t place(float x, float y, float size);  // (0,0) of the drawing comes at (x,y)
place_t place_mirror(float x, float y, float size);
place_t place_turned(float x, float y, float size, float turn, float cx, float cy);  // (cx,cy) comes at (x,y)

void pen_clear(int tone);
void pen_box(int x, int y, int w, int h, int tone);
void pen_disc(float x, float y, float r, int tone);
void pen_line(float ax, float ay, float bx, float by, float w, int tone);
void pen_art(art_t a, place_t p);             // all of it
void pen_tone(art_t a, place_t p, int tone);  // its fills, only where the sheet is still white

// The same, as a hand does it: continues where it was for about so many pixels, and
// is true as long as there is more
typedef struct {
    int stroke, nib;
} hand_t;
bool pen_draw(art_t a, place_t p, hand_t* h, float length);
void pen_at(float* x, float* y);  // where the pen was last

void pen_text(int x, int y, const char* t, int wide, int high, int tone);  // 8 x wide for a letter, high for the line

void pen_plane(uint8_t plane[INK_BYTES], int from);  // a bit is 0 where the tone is at least `from`
