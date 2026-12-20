// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT

#include "conduct.h"

#include "plat.h"
#include "round.h"
#include "sound.h"

#define OFTEN 15  // frames, at least: so that they know that we are there

int conduct(uint8_t to[CONDUCT_MOST]) {
    static const uint8_t tell[][2] = {{SOUND_SLAM, LINE_SLAM}, {SOUND_DROP, LINE_DROP}, {SOUND_BURP, LINE_BURP}, {SOUND_FOUND, LINE_FOUND}, {SOUND_LAND, LINE_LAND}};
    static unsigned      told[SOUNDS];
    static int           last = -2, frames, bpm;
    int                  n = 0;
    const int            step = sound_step(), phase = sound_beat();
    frames++;
    plat_lock(), n = round_tell(to), plat_unlock();
    if (step != last || frames >= OFTEN) {
        if (step < 0 || phase < 0) line_message(to + n, LINE_QUIET, 0, 0, 0);
        else {
            if (step % 4 == 0 || bpm == 0) plat_lock(), bpm = (int)(sound_bpm() + 0.5f), plat_unlock();
            line_message(to + n, LINE_BEAT, step, phase, bpm);
        }
        n += LINE_SIZE, last = step, frames = 0;
    }
    for (int i = 0; i < (int)(sizeof(tell) / sizeof(tell[0])); i++) {
        const unsigned now = sound_asked(tell[i][0]);
        if (now == told[tell[i][0]] || n + LINE_SIZE > CONDUCT_MOST) continue;  // the rest comes with the next frame
        told[tell[i][0]] = now;
        line_message(to + n, LINE_EVENT, tell[i][1], 0, 0);
        n += LINE_SIZE;
    }
    return n;
}
