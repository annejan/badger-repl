// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// "Please do dig.": the badger and the sand of the Tanmatsu, in ink. 296 x 128 grains.
#pragma once

#include <stdbool.h>

enum { GO_DOWN = 1, GO_RIGHT = 2, GO_UP = 4, GO_LEFT = 8 };  // as the pads are numbered, from the first of them
#define GO_ANY 15

void burrow_make(void);            // once
void burrow_start(void);           // a new ground, and he falls in
void burrow_step(int go, bool alone);  // a 30th of a second; alone: nobody says where to, so he thinks of something
bool burrow_still(void);           // he stands and has nothing to do
bool burrow_bumps(void);           // since the last time he asked: he worked hard, for the motor
void burrow_where(int* x, int* y);
void burrow_paint(void);           // on the sheet
