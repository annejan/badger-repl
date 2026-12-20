// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// All that one hears of this badge: the Tanmatsu's synthesizer (../../src/sound.c), and the
// weather of this story. The speaker is small: nothing below 150 Hz, and both sides are one.
#pragma once

#include <stdint.h>

#define NOISE_HZ 44100

void   noise_mix(int16_t* stereo, int frames, int volume);  // volume: 0 to 100. The thread of the sound
void   noise_air(int rain, int fire, int gold);             // each 0 to 100; from any thread
void   noise_song(int level);                               // 0 to 3, with the next bar. The story's thread
double noise_beat(void);                                    // 0 up to 4: where in its bar; -1: no music
