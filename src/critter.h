// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Critters: generators from Python that live in the ground, world.spawn(gen)
// (src/py/modworld.c). Each step one does what its generator said last, and
// asks for the next; Python answers between lines (repl.c). Who has no answer
// yet waits: the picture never does. All with the lock.

#pragma once

#include <stdbool.h>
#include <stdint.h>

#define CRITTERS 12

// What a generator can say. DO_DROP: a grain of kind a; DO_MOVE: by (a, b)
enum { DO_NOTHING, DO_LEFT, DO_RIGHT, DO_UP, DO_DOWN, DO_DIG, DO_JUMP, DO_DROP, DO_MOVE, DO_END, DO_POP };

void critters_reset(void);
int  critter_new(int x);                      // on the ground at x; -1: there are CRITTERS already
bool critter_asks(int i);                     // it wants its next step: asked once, then it waits
void critter_do(int i, int what, int a, int b);
bool critters_asking(void);                   // one of them waits for Python
void critters_step(void);                     // after the badger
void critters_draw(uint16_t* screen, int camera);
