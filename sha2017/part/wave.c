// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT

#include "wave.h"

#include <string.h>

static void rows(uint8_t volts, int flags, int row[4]) {
    for (int i = 0; i < 4; i++) row[i] = volts >> i * 2 & 3;
    if (flags & WAVE_FIRST)
        for (int i = 0; i < 2; i++) {  // both at once: as the 2018 firmware, a change wins
            int v = row[i] | row[i + 2];
            if (v == 3) v = i ? 2 : 1;
            row[i] = row[i + 2] = v;
        }
    if (flags & WAVE_PARTIAL) row[0] = row[3] = 0;
}

int wave_lut(const wave_t* w, int flags, uint8_t lut[WAVE_LUT]) {
    int frames = 0, row[4];
    memset(lut, 0, WAVE_LUT);
    for (int n = 0; w[n].frames; n++) {
        if (n == 14) return -1;
        rows(w[n].volts, flags, row);
        const int group = n / 2, phase = n % 2;  // of seven groups, the first two of their four phases
        for (int i = 0; i < 4; i++) lut[i * 7 + group] |= (uint8_t)(row[i] << (3 - phase) * 2);
        lut[35 + group * 5 + phase] = w[n].frames;
        frames += w[n].frames;
    }
    return frames;
}

void wave_charge(const wave_t* w, int flags, int charge[4]) {
    int row[4];
    memset(charge, 0, sizeof(int) * 4);
    for (; w->frames; w++) {
        rows(w->volts, flags, row);
        for (int i = 0; i < 4; i++) charge[i] += row[i] == 1 ? w->frames : row[i] == 2 ? -w->frames : 0;
    }
}
