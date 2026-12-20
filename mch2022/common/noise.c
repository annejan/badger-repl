// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
#include "noise.h"

#include <math.h>
#include <stdatomic.h>
#include <stdbool.h>

#include "plat.h"
#include "sound.h"

// sound.c is built with these names here: story.c has its own, because the beat may come over the wire
int music_beat(void);
int music_step(void);

#define TEMPO 124

static atomic_int rain_is, fire_is, gold_is, beat_is = -1;
void noise_air(int rain, int fire, int gold) {
    rain_is = rain;
    fire_is = fire;
    gold_is = gold;
}
void noise_song(int level) {
    static int was;
    if (level == was) return;
    was = level;
    plat_lock();
    sound_tempo(TEMPO), sound_song(level);
    plat_unlock();
}
double noise_beat(void) {
    const int b = beat_is;
    return b < 0 ? -1 : b / 256.;
}

static uint32_t seed = 2022;
static inline float white(void) {  // -1 to 1
    seed = seed * 1664525u + 1013904223u;
    return (float)(int32_t)seed * (1 / 2147483648.f);
}
static inline bool now_and_then(float a_second) {
    return (white() + 1) * 0.5f < a_second / NOISE_HZ;
}
// A thing that rings for a moment: a drop, a spark, a coin
typedef struct {
    float y1, y2, a, b;
} ring_t;
static inline float ring(ring_t* r) {
    const float y = r->a * r->y1 - r->b * r->y2;
    r->y2 = r->y1, r->y1 = y;
    return y;
}
static void strike(ring_t* r, float hz, float fall, float loud) {  // fall: e^(-fall t)
    const float w = 6.2831853f * hz / NOISE_HZ, k = expf(-fall / NOISE_HZ);
    r->a = 2 * k * cosf(w), r->b = k * k;
    r->y1 = loud * sinf(w) * k, r->y2 = 0;  // it starts at zero
}
static float follow(float is, int to) {  // a piece of sound later: never a jump
    return is + ((float)to / 100 - is) * 0.02f;
}

void noise_mix(int16_t* stereo, int frames, int volume) {
    static float  rain, fire, gold, loud, low, soft, deep, x1, x2, y1, y2;
    static ring_t drop[4], spark[2], coin[4];
    static int    at;
    sound_mix(stereo, frames, NOISE_HZ);
    const int beat = music_beat(), step = music_step();
    beat_is        = beat < 0 || step < 0 ? -1 : step / 4 * 256 + beat;
    rain = follow(rain, rain_is), fire = follow(fire, fire_is), gold = follow(gold, gold_is);
    const bool  wet = rain > 0.002f, hot = fire > 0.002f, rich = gold > 0.002f;
    const float goal = (float)volume * (float)volume / 10000, each = (goal - loud) / (float)frames;
    for (int i = 0; i < frames; i++) {
        float x = (float)(stereo[2 * i] + stereo[2 * i + 1]) * (0.5f / 32768);
        if (wet) {  // far away it is a hiss; near by one hears each drop on the tents
            const float n = white();
            low += (n - low) * 0.45f, soft += (low - soft) * 0.06f;
            x += (low - soft) * 0.10f * rain;
            if (now_and_then(70 * rain)) strike(&drop[at++ & 3], 900 + 900 * (white() + 1), 160, 0.10f + 0.07f * white());
        }
        if (hot) {
            deep += (white() - deep) * 0.05f;
            x += deep * 0.07f * fire;
            if (now_and_then(11 * fire)) strike(&spark[at++ & 1], 1500 + 1200 * (white() + 1), 420, 0.16f + 0.14f * white());
        }
        if (rich && now_and_then(26 * gold)) strike(&coin[at++ & 3], 2600 + 1300 * (white() + 1), 30, 0.035f + 0.02f * white());
        for (int k = 0; k < 4; k++) x += ring(&drop[k]) + ring(&coin[k]);
        x += ring(&spark[0]) + ring(&spark[1]);
        // what the speaker cannot do only rattles in it: 12 dB an octave off, from 150 Hz (Butterworth)
        const float y = 0.985002f * (x - 2 * x1 + x2) + 1.969779f * y1 - 0.970228f * y2;
        x2 = x1, x1 = x, y2 = y1, y1 = y;
        loud += each;
        float z = y * loud;
        z = z > 0.98f ? 0.98f : z < -0.98f ? -0.98f : z;
        stereo[2 * i] = stereo[2 * i + 1] = (int16_t)(z * 32767);
    }
    // they ring out to numbers so small that each sum with them is slow
    for (int k = 0; k < 4; k++) {
        if (fabsf(drop[k].y1) + fabsf(drop[k].y2) < 1e-6f) drop[k].y1 = drop[k].y2 = 0;
        if (fabsf(coin[k].y1) + fabsf(coin[k].y2) < 1e-6f) coin[k].y1 = coin[k].y2 = 0;
        if (fabsf(spark[k & 1].y1) + fabsf(spark[k & 1].y2) < 1e-6f) spark[k & 1].y1 = spark[k & 1].y2 = 0;
    }
    if (fabsf(y1) + fabsf(y2) < 1e-9f) y1 = y2 = 0;
}
