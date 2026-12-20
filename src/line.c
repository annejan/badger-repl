// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT

#include "line.h"

#include <string.h>

#define GONE 1.0  // seconds without a message: no conductor any more

static uint8_t crc(const uint8_t* p, int n) {
    uint8_t c = 0xFF;  // not 0: a line that stays low is no message
    while (n--) {
        c ^= *p++;
        for (int i = 0; i < 8; i++) c = (uint8_t)(c & 0x80 ? c << 1 ^ 0x07 : c << 1);
    }
    return c;
}

void line_message(uint8_t to[LINE_SIZE], int what, int a, int b, int c) {
    to[0] = LINE_START, to[1] = (uint8_t)what, to[2] = (uint8_t)a, to[3] = (uint8_t)b, to[4] = (uint8_t)c;
    to[5] = crc(to, 5);
}

static int message(line_t* l, double now) {
    const uint8_t* g = l->got;
    l->good++, l->heard = true;
    if (g[1] == LINE_EVENT) return g[2];  // and the beat goes on as it was
    if (g[1] == LINE_BEAT && g[4] > 0) l->music = true, l->beat = (g[2] & 15) / 4 + g[3] / 256., l->bpm = g[4], l->at = now;
    if (g[1] == LINE_QUIET) l->music = false, l->at = now;
    return 0;
}

int line_byte(line_t* l, uint8_t byte, double now) {
    l->got[l->n++] = byte;
    int event = 0;
    if (l->n == LINE_SIZE && crc(l->got, LINE_SIZE - 1) == byte && l->got[0] == LINE_START) {
        event = message(l, now);
        l->n  = 0;
    }
    // No message: let go of bytes until the next one that may begin one
    while (l->n == LINE_SIZE || (l->n > 0 && l->got[0] != LINE_START)) {
        l->bad++;
        memmove(l->got, l->got + 1, (size_t)--l->n);
    }
    return event;
}

int line_now(const line_t* l, double now, double* beat) {
    if (!l->heard || now - l->at > GONE) return LINE_ALONE;
    if (!l->music) return LINE_REST;
    *beat = l->beat + (now - l->at) * l->bpm / 60;
    return LINE_MUSIC;
}
