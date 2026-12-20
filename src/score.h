// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The music that somebody made with beat.play(), as one sees it: a row for each
// track, the 16 steps of the bar that sounds now, and a light that runs along. And
// the badger dances to it. The film's songs do not do this. All with plat_lock().

#pragma once

#include <stdbool.h>
#include <stdint.h>

void score_reset(void);
void score_hand(void);                  // somebody asked for music; when it is the film, nobody dances
void score_show(bool is);               // also what a song plays; or nothing at all
void score_step(void);                  // the main thread: also before the sound of this frame
bool score_plays(void);                 // the same: there is music of beat.play()
void score_draw(uint16_t* screen);      // under the text's rules: it fades when the text does
