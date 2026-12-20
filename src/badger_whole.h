// SPDX-FileCopyrightText: Stichting Badge.Team (the mascots), and who drew these
// SPDX-License-Identifier: CC-BY-4.0
//
// All of him in one picture, a movement at a time, for when somebody draws him so.
// Written by tools/art.py import from the folder "whole" of the artist's package.
// What is NULL here is put together from the parts in badger_art.h. The letters
// are the same as there. Only badger.c includes this

#pragma once

#include <stddef.h>

enum { WHOLE_DIG, WHOLE_TOSS, WHOLE_BEGIN, WHOLE_STOP, WHOLE_CLIMB, WHOLE_WALK, WHOLES };

static const char (*const whole[WHOLES])[62][73] = {NULL, NULL, NULL, NULL, NULL, NULL};
