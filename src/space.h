// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The third dimension: into the badger's television, over the grid, up through
// the ten years, and around the hotel. While it is on, the flat world stands still.

#pragma once

#include <stdbool.h>
#include <stdint.h>

void space_init(void);  // once

// Ways to draw the hotel for less, for the human to choose (NOTES.md, "The hotel"). 0 is the film
enum {
    SPACE_NO_GLOW   = 1,  // the sign and the stars do not shine in the flight
    SPACE_HALF_GRID = 2,  // every other line of the ground, always
    SPACE_SPARSE    = 4,  // the rest of the hotel: fine lines only from 4 pixels apart (2.5)
};
void space_options(unsigned bits);  // with the lock, or before the film

// All with plat_lock()
void space_reset(void);                          // flat, at once
void space_go(bool deep);                        // into the television, or out of it again
int  space_dimensions(void);                     // 2 or 3
bool space_rests(void);                          // the flight is over, and before it goes back
bool space_on(void);                             // the picture is ours; a bit longer than there are three
void space_step(void);                           // 60 times a second while it is on
void space_draw(uint16_t* screen, int camera);   // without the text; camera: where the flat world stands

// ---- A ride is the same flight, but somebody steers: ride.c
void space_ride(void);                           // it starts, or starts again; with the lock

// For ride.c, while it draws. A place: from the middle of the road or the tunnel, y goes
// down, so far ahead of the camera. s: pixels for a thing as big as the tunnel's radius;
// c and n: how it all is turned there
typedef struct {
    float x, y, s, c, n;
} spot3_t;
bool     space_spot(float x, float y, float ahead, spot3_t* to);  // false: not to be seen
int      space_layer(float along);                                // of history.c: the one that is there in the tunnel
void     space_mouth(float* x, float* y);                         // hers, on the screen
void     space_quad(const float xy[8], uint32_t rgb);             // not hollow
void     space_disc(float x, float y, float r, uint32_t rgb);
void     space_box(int x0, int y0, int x1, int y1, uint32_t rgb);  // x1 and y1 are outside
uint32_t space_mix(uint32_t a, uint32_t b, float part);
float    space_kick(void);                                        // 1 at the drum, then less
void     space_confetti(float x, float y, int n);
void     space_papers(void);                                      // draws all that fly
