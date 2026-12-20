// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The synthesizer. Everything is made in pieces of at most SEG samples: what
// changes slowly (filters, envelopes, glides) is worked out once a piece, and
// each loudness goes in a straight line to its next value, so nothing clicks.
// A piece ends where a step of the music begins.

#include "sound.h"

#include <stdatomic.h>
#include <math.h>
#include <string.h>

#include "plat.h"
#include "song.h"

#define SEG    32
#define TEMPO  116
#define SWING  14
#define TAU    6.2831853f
#define PHASES 4294967296.0f

static float rate, per;  // samples a second, and 1 / rate
static float sines[1025], saws[2048], edges[2048], pitch[128];

// What goes where, for one piece
static float dry_l[SEG], dry_r[SEG], to_echo[SEG], to_verb[SEG];

static unsigned seed = 1;
static inline float noise(void) {  // -1 to 1
    seed = seed * 1664525 + 1013904223;
    return (float)(int32_t)seed * (1 / 2147483648.0f);
}
static float chance(float from, float to) {
    return from + (to - from) * (noise() * 0.5f + 0.5f);
}
static inline float wave(const float* t, uint32_t p) {
    const uint32_t i = p >> 22;
    return t[i] + (t[i + 1] - t[i]) * (float)(p & 0x3fffff) * (1 / 4194304.0f);
}
static inline float drive(float x) {  // soft up to 1, which it reaches at 1.5
    x = x > 1.5f ? 1.5f : x < -1.5f ? -1.5f : x;
    return x - x * x * x * 0.14814815f;
}
// A filter with two poles: low, band and high at once
typedef struct {
    float s1, s2;
} svf_t;
typedef struct {
    float a1, a2, a3, k;
} coef_t;
static coef_t tune(float hz, float k) {
    if (hz > rate * 0.4f) hz = rate * 0.4f;
    const float x = 3.14159265f * hz * per, g = x * (15 - x * x) / (15 - 6 * x * x);
    coef_t      c;
    c.k  = k;
    c.a1 = 1 / (1 + g * (g + k));
    c.a2 = g * c.a1;
    c.a3 = g * c.a2;
    return c;
}
static inline float filter(svf_t* f, const coef_t* c, float in, float* band) {
    const float v3 = in - f->s2, v1 = c->a1 * f->s1 + c->a2 * v3, v2 = f->s2 + c->a2 * f->s1 + c->a3 * v3;
    f->s1 = 2 * v1 - f->s1;
    f->s2 = 2 * v2 - f->s2;
    *band = v1;
    return v2;
}

// --- Hits: the drums and the effects. A tone that glides and a filtered noise
typedef struct {
    float   wait;                             // seconds
    float   level, attack, fall;              // up in so many seconds, then down: e^(-fall t)
    float   tone, from, to, glide, push;      // the tone, its glide in Hz, its drive
    float   air, air_fall, cut, cut_to, sweep, k;  // the noise and its filter
    uint8_t mode;                             // LOW, BAND, HIGH
    float   grit, shake;                      // loudness at random, or trembling, so many times a second
    float   pan, echo, verb;
    bool    duck;
} sort_t;
enum { LOW, BAND, HIGH };
typedef struct {
    sort_t   s;
    bool     on;
    float    t, amp, air, f, cut, rough, gain_t, gain_n, last;
    uint32_t p;
    svf_t    filter;
} hit_t;
enum { H_KICK, H_SNARE, H_CLAP, H_HAT = H_CLAP + 3, H_OPEN, H_DROP, H_CRASH, H_RISE, H_FREE, HITS = H_FREE + 12 };
static hit_t hits[HITS];
static float pop_l, pop_r;  // where a sound was cut off: the rest of it, fading

static void hit(int slot, const sort_t* s, float level) {
    hit_t* h = &hits[slot];
    if (h->on) pop_l += h->last * (1 - h->s.pan), pop_r += h->last * (1 + h->s.pan);
    memset(h, 0, sizeof(*h));
    h->s = *s;
    h->s.level *= level;
    h->on    = true;
    h->f     = s->from;
    h->cut   = s->cut;
    h->rough = 1;
}
static void effect(const sort_t* s, float level) {
    int best = H_FREE;
    for (int i = H_FREE; i < HITS; i++) {
        if (!hits[i].on) {
            best = i;
            break;
        }
        if (hits[i].t > hits[best].t) best = i;
    }
    hit(best, s, level);
}
static void hit_make(hit_t* h, int n, float dt, float duck) {
    const sort_t* s = &h->s;
    if (s->wait > 0) {
        h->s.wait -= dt;
        return;
    }
    h->t += dt;
    if (h->t < s->attack) {
        h->amp = h->air = h->t / s->attack;
    } else {
        const float a = s->fall * dt, b = s->air_fall * dt;
        h->amp = h->amp == 0 ? 1 : h->amp * (a < 0.9f ? 1 - a : 0.1f);
        h->air = h->air == 0 ? 1 : h->air * (b < 0.9f ? 1 - b : 0.1f);
        if (h->amp * (s->tone != 0) + h->air * (s->air != 0) < 0.0005f) h->on = false, h->amp = h->air = 0;
    }
    float level = s->level * (s->duck ? duck : 1);
    if (s->grit > 0) {
        if (chance(0, 1) < s->grit * dt) h->rough = chance(0, 1), h->rough *= h->rough * 1.8f;
        level *= h->rough;
    }
    if (s->shake > 0) level *= 0.55f + 0.45f * wave(sines, (uint32_t)((h->t * s->shake - (float)(int)(h->t * s->shake)) * 4294967040.0f));
    const float g = s->glide * dt, w = s->sweep * dt;
    h->f += (s->to - h->f) * (g < 1 ? g : 1);
    h->cut += (s->cut_to - h->cut) * (w < 1 ? w : 1);
    const float    tone = level * s->tone * h->amp, air = level * s->air * h->air;
    const float    dg = (tone - h->gain_t) / (float)n, da = (air - h->gain_n) / (float)n;
    const float    l = 1 - s->pan, r = 1 + s->pan;
    const uint32_t step = (uint32_t)(h->f * per * PHASES);
    float          gt = h->gain_t, ga = h->gain_n, x = 0;
    const bool     sounds = tone + h->gain_t > 0.0001f, blows = air + h->gain_n > 0.0001f;
    const coef_t   c = blows ? tune(h->cut, s->k) : (coef_t){0};
    for (int i = 0; i < n; i++) {
        x = 0;
        if (sounds) gt += dg, x = drive(wave(sines, h->p += step) * s->push) * gt;
        if (blows) {
            float       band;
            const float in = noise(), low = filter(&h->filter, &c, in, &band);
            ga += da;
            x += (s->mode == LOW ? low : s->mode == BAND ? band * c.k : in - c.k * band - low) * ga;
        }
        dry_l[i] += x * l;
        dry_r[i] += x * r;
        to_echo[i] += x * s->echo;
        to_verb[i] += x * s->verb;
    }
    h->last   = x;
    h->gain_t = tone;
    h->gain_n = air;
}

static const sort_t kick  = {.level = 0.50f, .fall = 8, .tone = 1, .from = 430, .to = 50, .glide = 38, .push = 3, .air = 0.9f, .air_fall = 170, .cut = 2600, .cut_to = 2600, .k = 1};
static const sort_t snare = {.level = 0.40f, .attack = 0.0007f, .fall = 22, .tone = 0.8f, .from = 330, .to = 182, .glide = 60, .push = 1.3f, .air = 1.1f, .air_fall = 15, .cut = 3300, .cut_to = 2400, .sweep = 12, .k = 1.2f, .mode = BAND, .verb = 0.22f, .pan = 0.08f};
static const sort_t clap  = {.level = 1.00f, .attack = 0.0007f, .air = 1, .air_fall = 120, .cut = 1500, .cut_to = 1500, .k = 0.55f, .mode = BAND, .verb = 0.3f, .pan = -0.1f};
static const sort_t hat   = {.level = 0.19f, .attack = 0.0007f, .air = 1, .air_fall = 75, .cut = 7500, .cut_to = 7500, .k = 0.8f, .mode = HIGH, .pan = 0.25f};
static const sort_t open  = {.level = 0.17f, .attack = 0.0007f, .air = 1, .air_fall = 16, .cut = 6500, .cut_to = 7500, .sweep = 5, .k = 0.7f, .mode = HIGH, .pan = 0.25f, .verb = 0.05f};
static const sort_t drop  = {.level = 0.15f, .attack = 0.002f, .fall = 24, .tone = 1, .glide = 26, .push = 0.9f, .echo = 0.5f, .verb = 0.7f};
static const sort_t crash = {.level = 0.11f, .attack = 0.0007f, .air = 1, .air_fall = 2.6f, .cut = 4200, .cut_to = 6500, .sweep = 2, .k = 1.1f, .mode = HIGH, .verb = 0.5f, .pan = -0.3f, .duck = true};
static const sort_t rise  = {.level = 0.16f, .air = 1, .air_fall = 30, .cut = 500, .cut_to = 9000, .k = 0.5f, .mode = BAND, .verb = 0.4f, .echo = 0.1f};

// --- Bells: a sine that bends a sine
#define BELLS 8
typedef struct {
    float    wait, f, amp, bend, gain, level, pan, last;
    uint32_t p, q;
} bell_t;
static bell_t bells[BELLS];
static void   bell(float hz, float level, float wait, float pan) {
    int best = 0;
    for (int i = 1; i < BELLS; i++)
        if (bells[i].amp < bells[best].amp) best = i;
    bell_t* b = &bells[best];
    pop_l += b->last * (1 - b->pan), pop_r += b->last * (1 + b->pan);
    memset(b, 0, sizeof(*b));
    b->wait = wait, b->f = hz, b->amp = 1, b->bend = 1, b->level = level, b->pan = pan;
}
static void bell_make(bell_t* b, int n, float dt, float duck) {
    if (b->wait > 0) {
        b->wait -= dt;
        return;
    }
    if (b->amp == 0) return;
    b->amp *= 1 - 2.3f * dt;
    b->bend *= 1 - 7 * dt;
    if (b->amp < 0.002f) b->amp = 0;
    const float    to = b->amp * b->level * duck, d = (to - b->gain) / (float)n;
    const float    l = 1 - b->pan, r = 1 + b->pan, bend = (0.10f + 0.34f * b->bend) * PHASES * 0.5f;
    const uint32_t step = (uint32_t)(b->f * per * PHASES), step2 = (uint32_t)(b->f * 3.003f * per * PHASES);
    float          g = b->gain, x = 0;
    for (int i = 0; i < n; i++) {
        g += d;
        x = wave(sines, (b->p += step) + (uint32_t)(int32_t)(wave(sines, b->q += step2) * bend)) * g;
        dry_l[i] += x * l;
        dry_r[i] += x * r;
        to_echo[i] += x * 0.4f;
        to_verb[i] += x * 0.55f;
    }
    b->gain = to;
    b->last = b->amp > 0 ? x : 0;
}

// --- Voices: a pulse and a saw through a filter. The bass, the leads, the chip
typedef struct {
    float    f, to, gate, amp, env, gain, t, level;
    uint32_t p, q;
    svf_t    filter;
} voice_t;
typedef struct {
    float attack, hold, fall, release;  // per second; the loudness it falls to
    float width, wobble, saw, below;    // the pulse, how its width moves, the saw's and the low sine's part
    float cut, open, shut, track, k;    // the filter: its lowest, what the envelope adds, how fast that goes
    float push, level, pan, echo, verb, shiver, glide;
} voice_sort_t;
static const voice_sort_t bass_is = {.attack = 500, .hold = 0.6f, .fall = 5, .release = 45, .width = 0.5f, .saw = 0.9f, .below = 0.5f, .cut = 330, .open = 3000, .shut = 7, .track = 2.5f, .k = 0.75f, .push = 2.4f, .level = 0.225f, .glide = 90};
static const voice_sort_t lead_is = {.attack = 300, .hold = 0.62f, .fall = 5, .release = 22, .width = 0.36f, .wobble = 0.10f, .saw = 0.35f, .below = 0.35f, .cut = 1500, .open = 3300, .shut = 4, .track = 2, .k = 1.1f, .push = 0.9f, .level = 0.225f, .echo = 0.30f, .verb = 0.22f, .shiver = 1, .glide = 120};
static const voice_sort_t under_is = {.attack = 200, .hold = 0.6f, .fall = 5, .release = 22, .width = 0.5f, .wobble = 0.06f, .saw = 0, .below = 0.3f, .cut = 1100, .open = 1900, .shut = 4, .track = 2, .k = 1.2f, .push = 0.9f, .level = 0.13f, .pan = 0.4f, .echo = 0.25f, .verb = 0.3f, .shiver = 0.8f, .glide = 120};
static const voice_sort_t chip_is = {.attack = 600, .hold = 0.04f, .fall = 11, .release = 70, .width = 0.25f, .wobble = 0.06f, .cut = 500, .open = 1500, .shut = 12, .track = 1, .k = 0.8f, .push = 0.9f, .level = 0.165f, .echo = 0.26f, .verb = 0.16f, .glide = 2000};
static voice_t bass, leads[2], chips[2];
static float   lfo, bright = 0.4f;

static void voice_on(voice_t* v, float hz, float gate, float level) {
    if (v->amp < 0.01f) v->f = hz;
    v->to = hz, v->gate = gate, v->level = level, v->env = 1, v->t = 0;
}
// inline: what a sort does not have costs nothing
static inline __attribute__((always_inline)) void voice_make(voice_t* v, const voice_sort_t* s, const float* saw, int n, float dt, float duck, float pan) {
    if (v->gate <= 0 && v->amp == 0) return;
    const float was = v->gain;
    v->t += dt;
    if (v->gate > 0) {
        v->gate -= dt;
        // up at once, then down to what is held
        const float goal = v->t < 1.6f / s->attack ? 1.15f : s->hold, k = (v->t < 1.6f / s->attack ? s->attack : s->fall) * dt;
        v->amp += (goal - v->amp) * (k < 1 ? k : 1);
    } else {
        v->amp -= v->amp * s->release * dt;
        if (v->amp < 0.0008f) v->amp = 0;
    }
    v->env -= v->env * s->shut * dt;
    const float glide = s->glide * dt;
    v->f += (v->to - v->f) * (glide < 1 ? glide : 1);
    float hz = v->f;
    if (s->shiver > 0 && v->t > 0.22f) {
        const float deep = v->t - 0.22f < 0.3f ? (v->t - 0.22f) / 0.3f : 1, at = v->t * 5.4f;
        hz *= 1 + 0.0075f * s->shiver * deep * wave(sines, (uint32_t)((at - (float)(int)at) * 4294967040.0f));
    }
    v->gain           = v->amp * v->level * s->level * duck;
    const coef_t c    = tune((s->cut + s->track * hz + s->open * v->env) * (0.45f + 1.1f * bright), s->k);
    const float    d = (v->gain - was) / (float)n, l = 1 - s->pan - pan, r = 1 + s->pan + pan;
    const uint32_t step = (uint32_t)(hz * per * PHASES), step2 = (uint32_t)(hz * 1.004f * per * PHASES);
    const uint32_t width = (uint32_t)((s->width + s->wobble * wave(sines, (uint32_t)(lfo * 4294967040.0f))) * PHASES);
    uint32_t       p = v->p, q = v->q;
    svf_t          f = v->filter;
    float          g = was;
    for (int i = 0; i < n; i++) {
        g += d;
        p += step;
        float x = (saw[p >> 21] - saw[(p - width) >> 21]) * 0.62f;  // two saws make a pulse
        if (s->saw > 0) x += saw[(q += step2) >> 21] * s->saw;       // a little out of tune with it
        float band;
        x = filter(&f, &c, x, &band);
        if (s->below > 0) x += wave(sines, p) * s->below;
        x = (s->push > 1 ? drive(x * s->push) : x) * g;
        dry_l[i] += x * l;
        dry_r[i] += x * r;
        if (s->echo > 0) to_echo[i] += x * s->echo;
        if (s->verb > 0) to_verb[i] += x * s->verb;
    }
    v->filter = f;
    v->p = p, v->q = q;
}

// --- The pad: chords of four, two sets of voices: one comes while one goes
typedef struct {
    float    f, gate, amp, gain;
    uint32_t p, q;
} soft_t;
static soft_t pads[8];
static int    pad_set;
static svf_t  pad_l, pad_r;
static void   pad_on(const uint8_t* note, float gate) {
    for (int i = 0; i < 8; i++) pads[i].gate = 0;
    pad_set ^= 4;
    for (int i = 0; i < 4; i++)
        if (note[i] != 0) pads[pad_set + i].f = pitch[note[i]], pads[pad_set + i].gate = gate;
}
static void pad_make(int n, float dt, float duck) {
    float l[SEG], r[SEG];
    bool  any = false;
    for (int v = 0; v < 8; v++) {
        soft_t* s = &pads[v];
        if (s->gate <= 0 && s->amp == 0) continue;
        if (!any) memset(l, 0, sizeof(l)), memset(r, 0, sizeof(r));
        any = true;
        if (s->gate > 0) s->gate -= dt, s->amp += (1 - s->amp) * 7 * dt;
        else if ((s->amp -= s->amp * 5 * dt) < 0.002f) s->amp = 0;
        const float    to = s->amp * 0.075f * duck, d = (to - s->gain) / (float)n;
        const float    hz = s->f * per * PHASES;
        const uint32_t a = (uint32_t)(hz * 1.0031f), b = (uint32_t)(hz * 0.9968f);
        float          g = s->gain;
        for (int i = 0; i < n; i++) g += d, l[i] += saws[(s->p += a) >> 21] * g, r[i] += saws[(s->q += b) >> 21] * g;
        s->gain = to;
    }
    if (!any) return;
    const coef_t c = tune(250 + 3400 * bright * bright + 160 * wave(sines, (uint32_t)(lfo * 4294967040.0f)), 0.9f);
    for (int i = 0; i < n; i++) {
        float       band;
        const float x = filter(&pad_l, &c, l[i], &band), y = filter(&pad_r, &c, r[i], &band);
        dry_l[i] += x;
        dry_r[i] += y;
        to_verb[i] += (x + y) * 0.2f;
    }
}

// --- The rooms: an echo of three steps from side to side, and a cave. At half
// the rate: what comes back is never bright
#define ECHO 16384  // of those samples, a side; a power of two
#define LINE 2048
static int16_t *      echo_l, *echo_r;
static unsigned       echo_at, verb_at;
static float          echo_time, low_l, low_r;
static const uint16_t line_is[4] = {727, 911, 1187, 1453}, smear_is[2] = {121, 277};
static float*         line[4];
static float          smear[2][512], damp[4];
static bool           half;
static float          half_e, half_v, wet_l, wet_r, wet_l0, wet_r0;
static void           rooms_make(int n, int goal) {
    if (echo_time == 0) echo_time = (float)goal;
    // a new tempo: the old echoes bend to it, as on a tape
    float way = ((float)goal - echo_time) * 0.004f;
    way       = way > 6 ? 6 : way < -6 ? -6 : way;
    if (way < 0.01f && way > -0.01f) way = 0, echo_time = (float)goal;
    const float step = way * 2 / (float)n;
    for (int i = 0; i < n; i++) {
        if ((half = !half)) {
            half_e = to_echo[i], half_v = to_verb[i];
            dry_l[i] += (wet_l0 + wet_l) * 0.5f;
            dry_r[i] += (wet_r0 + wet_r) * 0.5f;
            continue;
        }
        dry_l[i] += wet_l0 = wet_l;
        dry_r[i] += wet_r0 = wet_r;

        echo_time += step;
        const int      whole = (int)echo_time;
        const unsigned a     = (echo_at - (unsigned)whole) & (ECHO - 1);
        float          l = (float)echo_l[a], r = (float)echo_r[a];
        if (step != 0) {
            const unsigned b    = (a - 1) & (ECHO - 1);
            const float    part = echo_time - (float)whole;
            l += ((float)echo_l[b] - l) * part, r += ((float)echo_r[b] - r) * part;
        }
        low_l += (l - low_l) * 0.66f;
        low_r += (r - low_r) * 0.66f;
        float in = (half_e + to_echo[i]) * 10000 + low_r * 0.5f;
        in       = in > 32000 ? 32000 : in < -32000 ? -32000 : in;
        echo_l[echo_at] = (int16_t)in;
        echo_r[echo_at] = (int16_t)(low_l * 0.82f);
        echo_at         = (echo_at + 1) & (ECHO - 1);
        const float el = low_l * (1 / 20000.0f), er = low_r * (1 / 20000.0f);

        float x = (half_v + to_verb[i]) * 0.5f + (el + er) * 0.12f + 1e-12f;
        for (int k = 0; k < 2; k++) {
            const float old = smear[k][(verb_at - smear_is[k]) & 511], now = x - old * 0.6f;
            smear[k][verb_at & 511] = now;
            x                       = old + now * 0.6f;
        }
        for (int k = 0; k < 4; k++) damp[k] += (line[k][(verb_at - line_is[k]) & (LINE - 1)] - damp[k]) * 0.68f;
        const float sum = (damp[0] + damp[1] + damp[2] + damp[3]) * 0.5f;
        x *= 0.35f;
        line[0][verb_at] = x + (damp[0] - sum) * 0.88f;
        line[1][verb_at] = -x + (damp[1] - sum) * 0.88f;
        line[2][verb_at] = x + (damp[2] - sum) * 0.88f;
        line[3][verb_at] = -x + (damp[3] - sum) * 0.88f;
        verb_at          = (verb_at + 1) & (LINE - 1);
        wet_l = el + (damp[0] + damp[2]) * 0.8f;
        wet_r = er + (damp[1] + damp[3]) * 0.8f;
    }
}

// --- What is played
static const char* const names[TRACKS] = {"kick", "snare", "clap", "hat", "drop", "bass", "arp", "lead", "lead2", "bell", "pad"};
typedef struct {
    pattern_t p;
    int       born;  // the bar it came in
    bool      mine;  // played by hand: the song leaves it alone
} track_t;
static track_t track[TRACKS];
// What Python asked, with the lock; the next bar takes it
static struct {
    pattern_t p;
    bool      is;
} next[TRACKS];
static int           next_song = -1;  // -1: as it was
static float         next_bpm  = TEMPO;
static int           next_swing = SWING, next_filter = -1;
static atomic_bool   asked;
static atomic_bool   hush;

static bool          running;
static int           level, bar, step, song_bar;  // the next step to come
static float         left, length, bpm = TEMPO, swing = SWING / 100.0f, hand = -1;
static float         pump, duck;  // the kick pushes the others away
static float         glow[TRACKS];
static volatile int  now_beat = -1, now_step = -1, now_bar = -1;
static volatile uint8_t now_glow[TRACKS];

int sound_beat(void) {
    return now_beat;
}
int sound_step(void) {
    return now_step;
}
int sound_bar(void) {
    return now_bar;
}
int sound_glow(int t) {
    return t < 0 || t >= TRACKS ? 0 : now_glow[t];
}
int sound_track(const char* name) {
    for (int i = 0; i < TRACKS; i++)
        if (strcmp(names[i], name) == 0) return i;
    return -1;
}

const char* sound_name(int t) {
    return names[t];
}
const pattern_t* sound_pattern(int t, int* at, bool* mine) {
    const track_t* k = &track[t];
    if (!running || k->p.len == 0 || now_step < 0) return NULL;
    const int steps = k->p.len * k->p.every, bars = (steps + 15) / 16;
    *at   = ((now_bar - k->born) % bars * 16 + now_step) % steps;
    *mine = k->mine;
    return &k->p;
}
float sound_bpm(void) {
    return next_bpm;
}
int sound_level(void) {
    return next_song >= 0 ? next_song : level;
}

static bool is_drum(int t) {
    return t <= T_DROP;
}
// The note of that name from `low` up, within an octave
static uint8_t place(int pc, int low) {
    return (uint8_t)(low + (pc - low % 12 + 12) % 12);
}
static const char* name_of(const char* s, int* pc) {  // a letter, # or b
    static const int8_t white[7] = {9, 11, 0, 2, 4, 5, 7};
    const int           c        = *s | 32;
    if (c < 'a' || c > 'g') return NULL;
    *pc = white[c - 'a'];
    s++;
    if (*s == '#') *pc += 1, s++;       // 12: b#4 is c5
    else if (*s == 'b') *pc -= 1, s++;  // -1: cb4 is b3
    return s;
}
const char* sound_parse(int t, const char* s, int every, pattern_t* to) {
    static const int8_t low[TRACKS] = {[T_BASS] = 33, [T_ARP] = 64, [T_LEAD] = 67, [T_LEAD2] = 59, [T_BELL] = 71, [T_PAD] = 52};
    memset(to, 0, sizeof(*to));
    to->every = (uint8_t)(every < 1 ? 1 : every > 64 ? 64 : every);
    while (*s != '\0') {
        const char* const here = s;
        if (*s == ' ' || *s == '|') {
            s++;
            continue;
        }
        if (to->len == CELLS) {
            to->len++;  // too many
            return here;
        }
        uint8_t* note = to->note[to->len++];
        if (*s == '.' || *s == '-') {
            note[0] = *s++ == '-' && !is_drum(t) ? HOLD : 0;
            continue;
        }
        if (is_drum(t)) {
            note[0] = *s == 'o' ? 1 : *s == 'x' ? 2 : *s == 'X' ? 3 : 0;
            if (note[0] == 0) return here;
            s++;
            continue;
        }
        for (int n = 0; n < 4;) {
            int pc;
            if ((s = name_of(s, &pc)) == NULL) return here;
            const bool many = t == T_PAD || t == T_ARP || t == T_BELL;
            if (*s >= '0' && *s <= '8' && !(many && *s == '7')) {  // a note; a pad's g7 is a chord
                note[n++] = (uint8_t)(12 * (*s++ - '0' + 1) + pc);
                if (*s != '+') goto next_cell;
                if (n == 4) return here;
                s++;
                continue;
            }
            // a chord: m, 7, m7, maj7, sus
            int third = 4, seventh = -1;
            if (strncmp(s, "maj7", 4) == 0) seventh = 11, s += 4;
            else if (strncmp(s, "sus", 3) == 0) third = 5, s += 3;
            else {
                if (*s == 'm') third = 3, s++;
                if (*s == '7') seventh = 10, s++;
            }
            int root = pc;
            if (*s == '/' && (s = name_of(s + 1, &root)) == NULL) return here;
            if (!many) {
                note[0] = place(t == T_BASS ? root : pc, low[t]);
                break;
            }
            // each tone in the same octave: from chord to chord the voices move little
            note[0] = place(pc, low[t]), note[1] = place((pc + third) % 12, low[t]), note[2] = place((pc + 7) % 12, low[t]);
            if (seventh >= 0) note[3] = place((pc + seventh) % 12, low[t]);
            for (int i = 1; i < 4; i++)  // from low to high, for the arpeggio
                for (int k = i; k > 0 && note[k] != 0 && note[k] < note[k - 1]; k--) {
                    const uint8_t x = note[k];
                    note[k]         = note[k - 1];
                    note[k - 1]     = x;
                }
            break;
        }
        if (*s != '\0' && strchr(" |.-", *s) == NULL) return here;
    next_cell:;
    }
    return NULL;
}
void sound_play(int t, const pattern_t* p) {
    next[t].p  = *p;
    next[t].is = asked = true;
}
void sound_stop(int t) {
    static const pattern_t none = {.len = 0, .every = 1};
    if (t < 0) next_song = 0;
    for (int i = 0; i < TRACKS; i++)
        if (t < 0 || i == t) sound_play(i, &none);
}
void sound_song(int l) {
    next_song = l < 0 ? 0 : l > 3 ? 3 : l;
    for (int i = 0; i < TRACKS; i++) next[i].is = false;
    asked = true;
}
void sound_tempo(float b) {
    next_bpm = b;
    asked    = true;
}
void sound_swing(int percent) {
    next_swing = percent;
    asked      = true;
}
void sound_filter(int percent) {
    next_filter = percent;
    asked       = true;
}
bool sound_song_now(int* l, int* percent) {
    *l = next_song >= 0 ? next_song : level, *percent = next_filter;
    for (int i = 0; i < TRACKS; i++)
        if (next[i].is || (next_song < 0 && track[i].mine && track[i].p.len > 0)) return false;
    return true;
}
void sound_reset(void) {
    next_song = 0;
    for (int i = 0; i < TRACKS; i++) next[i].is = false;
    next_bpm    = TEMPO;
    next_swing  = SWING;
    next_filter = -1;
    asked       = false;
    hush        = true;
}

// How long the note in this cell lasts, in cells
static int cells(const pattern_t* p, int at) {
    int n = 1;
    while (n < p->len && p->note[(at + n) % p->len][0] == HOLD) n++;
    return n;
}
static void trigger(int t, const pattern_t* p, int cell, bool first) {
    const uint8_t* note = p->note[cell];
    const float    cell_s = (float)p->every * 15 / bpm;
    if (t == T_ARP) {  // up and down through the chord, as long as it holds
        static const uint8_t way[16] = {0, 2, 1, 3, 2, 4, 3, 5, 4, 3, 5, 2, 4, 1, 3, 2};
        while (note[0] == HOLD && cell > 0) note = p->note[--cell];
        if (note[0] == 0 || note[0] == HOLD) return;
        int n = 1;
        while (n < 4 && note[n] != 0) n++;
        if (n == 1 && !first) return;
        const int k = n == 1 ? 0 : way[step], m = note[k % n] + 12 * (k / n);
        voice_on(&chips[step & 1], pitch[m < 127 ? m : 127], 0.6f * 15 / bpm, step % 4 == 2 ? 1 : step & 1 ? 0.62f : 0.8f);
        glow[t] = 1;
        return;
    }
    if (!first || note[0] == 0 || note[0] == HOLD) return;
    const float long_s = cell_s * (float)cells(p, cell);
    const float loud   = note[0] == 1 ? 0.35f : note[0] == 2 ? 0.8f : 1;
    float       shown  = 1;
    switch (t) {
        case T_KICK:
            hit(H_KICK, &kick, loud > 0.5f ? 0.7f + 0.3f * loud : loud);
            pump  = loud > 0.5f ? 1 : 0.4f;
            shown = loud;
            break;
        case T_SNARE:
            hit(H_SNARE, &snare, loud * chance(0.9f, 1.05f));
            shown = loud;
            break;
        case T_CLAP:
            for (int i = 0; i < 3; i++) {  // three pairs of hands
                sort_t s = clap;
                s.wait   = (float)i * 0.011f + (i > 0 ? chance(0, 0.002f) : 0);
                if (i == 2) s.air_fall = 18;
                hit(H_CLAP + i, &s, loud * (i == 2 ? 1 : 0.6f));
            }
            break;
        case T_HAT: {
            if (note[0] == 1) {
                hit(H_OPEN, &open, chance(0.9f, 1));
                break;
            }
            hits[H_OPEN].s.air_fall = 90;  // the pedal shuts it
            hit(H_HAT, &hat, loud * (step % 4 == 2 ? 1.15f : step & 1 ? 0.55f : 0.8f) * chance(0.85f, 1.1f));
            break;
        }
        case T_DROP: {  // water: it rings upward
            static const uint8_t high[4] = {83, 86, 88, 91};
            sort_t               s       = drop;
            s.to   = pitch[high[(unsigned)(chance(0, 3.99f))]];
            s.from = s.to * 0.55f;
            s.pan  = chance(-0.7f, 0.7f);
            hit(H_DROP, &s, loud);
            break;
        }
        case T_BASS: voice_on(&bass, pitch[note[0]], long_s * 0.92f, level == 1 ? 0.55f : 1); break;
        case T_LEAD: voice_on(&leads[0], pitch[note[0]], long_s * 0.9f, 1); break;
        case T_LEAD2: voice_on(&leads[1], pitch[note[0]], long_s * 0.9f, 1); break;
        case T_BELL:
            for (int i = 0; i < 4 && note[i] != 0; i++) bell(pitch[note[i]], 0.16f, (float)i * 0.012f, step & 4 ? 0.3f : -0.3f);
            break;
        default: pad_on(note, long_s);
    }
    glow[t] = shown;
}
static const section_t* section(void) {
    return level == 0 ? NULL : &song[level - 1][song_bar / 8];
}
static void song_part(void) {
    const section_t* s = section();
    for (int t = 0; t < TRACKS; t++) {
        if (track[t].mine) continue;
        track[t].born  = bar;
        track[t].p.len = 0;
        if (s != NULL && s->part[t].text != NULL) sound_parse(t, s->part[t].text, s->part[t].every, &track[t].p);
    }
    if (s != NULL && s->crash) hit(H_CRASH, &crash, 1);
}
static bool empty(void) {
    for (int t = 0; t < TRACKS; t++)
        if (track[t].p.len != 0) return false;
    return level == 0;
}
// What still sounds of a track that changes: a held note would have no end
static void let_go(int t) {
    switch (t) {
        case T_BASS: bass.gate = 0; break;
        case T_LEAD: leads[0].gate = 0; break;
        case T_LEAD2: leads[1].gate = 0; break;
        case T_PAD:
            for (int i = 0; i < 8; i++) pads[i].gate = 0;
            break;
        default: break;
    }
}
static void take(void) {  // a bar begins: what Python asked
    plat_lock();
    asked = false;
    bpm   = next_bpm;
    swing = (float)next_swing / 100;
    hand  = (float)next_filter / 100;
    if (next_song >= 0) {
        level = next_song, song_bar = -1;
        for (int t = 0; t < TRACKS; t++) track[t].mine = false, track[t].p.len = 0, let_go(t);
        hits[H_RISE].s.attack = 0;  // it falls now
        next_song = -1;
    }
    for (int t = 0; t < TRACKS; t++)
        if (next[t].is) track[t].p = next[t].p, track[t].born = bar, track[t].mine = true, next[t].is = false, let_go(t);
    plat_unlock();
}
static void play_step(void) {
    if (step == 0) {
        bar++;
        if (asked && !hush) take();
        if (level > 0) {
            song_bar = (song_bar + 1) % (8 * SECTIONS);
            if (song_bar % 8 == 0) song_part();
            if (section()->rise && song_bar % 8 == 4) {
                sort_t s = rise;
                s.attack = 15.0f * 59 / bpm;  // to the gap before the next part
                s.sweep  = 0.28f;
                hit(H_RISE, &s, 1);
            }
        }
        if (empty()) {
            running  = false;
            now_beat = now_step = now_bar = -1;
            return;
        }
    }
    for (int t = 0; t < TRACKS; t++) {
        const track_t* k = &track[t];
        if (k->p.len == 0) continue;
        const int steps = k->p.len * k->p.every, bars = (steps + 15) / 16;
        const int at = ((bar - k->born) % bars * 16 + step) % steps;
        trigger(t, &k->p, at / k->p.every, at % k->p.every == 0);
    }
    length = rate * 15 / bpm * (step & 1 ? 1 - swing : 1 + swing);
    left += length;
    now_bar = bar, now_step = step;
    step = (step + 1) % 16;
}

// --- Effects
static unsigned asks[SOUNDS], done[SOUNDS];
static float    since[SOUNDS], flash[SOUNDS];
static unsigned so_often[SOUNDS];  // since the start, for conduct.c
void sound_event(int s) {
    if (s < 0 || s >= SOUNDS) return;
    __atomic_fetch_add(&asks[s], 1, __ATOMIC_RELAXED);
    __atomic_fetch_add(&so_often[s], 1, __ATOMIC_RELAXED);
}
unsigned sound_asked(int s) {
    return __atomic_load_n(&so_often[s], __ATOMIC_RELAXED);
}
// For wake.c: how loud the music is, and which side is which
static atomic_int  night;
static atomic_bool swapped;
static atomic_uint shine = 0x5A4416;
static float       music = 1, turned;
void sound_found(uint32_t rgb) {
    shine = rgb;
    sound_event(SOUND_FOUND);
}
void sound_dark(int eyes) {
    night = eyes;
}
void sound_swap(bool is) {
    swapped = is;
}
static void key_down(float deep) {  // a plastic key: it clicks, it lands, it comes back
    const float size = chance(0.85f, 1.18f), side = chance(-0.25f, 0.25f), loud = chance(0.75f, 1.05f);
    effect(&(sort_t){.level = 0.17f, .attack = 0.0007f, .air = 1, .air_fall = 190, .cut = 2500 * size / deep, .cut_to = 1500 * size / deep, .sweep = 90, .k = 0.6f, .mode = BAND, .pan = side, .verb = 0.05f}, loud);
    effect(&(sort_t){.level = 0.15f, .wait = 0.004f, .attack = 0.0014f, .fall = 75, .tone = 1, .from = 420 * size / deep, .to = 235 * size / deep, .glide = 90, .push = 1, .air = 0.35f, .air_fall = 110, .cut = 700, .cut_to = 700, .k = 1, .pan = side, .verb = 0.06f}, loud * deep);
    effect(&(sort_t){.level = 0.048f, .wait = chance(0.055f, 0.1f), .attack = 0.0007f, .air = 1, .air_fall = 260, .cut = 3600 * size / deep, .cut_to = 3000, .k = 0.5f, .mode = BAND, .pan = side}, loud);
}
static void make_effect(int s) {
    const float a = chance(0.8f, 1.25f), side = chance(-0.3f, 0.3f);
    switch (s) {
        case SOUND_KEY: key_down(1); break;
        case SOUND_ENTER: key_down(1.45f); break;
        case SOUND_ERROR:  // "oh": down a step, and it sinks
            effect(&(sort_t){.level = 0.15f, .attack = 0.005f, .fall = 11, .tone = 1, .from = 392, .to = 392, .push = 1.5f, .verb = 0.2f, .echo = 0.1f}, 1);
            effect(&(sort_t){.level = 0.17f, .wait = 0.13f, .attack = 0.006f, .fall = 7.5f, .tone = 1, .from = 330, .to = 262, .glide = 5, .push = 1.6f, .verb = 0.3f, .echo = 0.2f}, 1);
            break;
        case SOUND_DIG:  // claws, then crumbs that fall
            effect(&(sort_t){.level = 0.75f, .attack = 0.012f, .air = 1, .air_fall = 24 * a, .cut = 700 * a, .cut_to = 1900 * a, .sweep = 14, .k = 0.7f, .mode = BAND, .grit = 260, .pan = side, .verb = 0.12f}, 1);
            effect(&(sort_t){.level = 0.30f, .wait = 0.05f * a, .attack = 0.01f, .air = 1, .air_fall = 13, .cut = 2600 * a, .cut_to = 1300, .sweep = 8, .k = 0.5f, .mode = BAND, .grit = 90, .pan = -side, .verb = 0.15f}, 1);
            effect(&(sort_t){.level = 0.20f, .attack = 0.004f, .fall = 40, .tone = 1, .from = 210 * a, .to = 110, .glide = 30, .push = 1.6f, .pan = side}, 1);
            break;
        case SOUND_LAND:
            effect(&(sort_t){.level = 0.48f, .attack = 0.0015f, .fall = 13, .tone = 1, .from = 230 * a, .to = 62, .glide = 32, .push = 2.2f, .air = 0.7f, .air_fall = 30, .cut = 900, .cut_to = 300, .sweep = 20, .k = 1, .verb = 0.2f}, 1);
            effect(&(sort_t){.level = 0.08f, .wait = 0.05f, .attack = 0.02f, .air = 1, .air_fall = 11, .cut = 2400, .cut_to = 1200, .sweep = 5, .k = 0.7f, .mode = BAND, .grit = 70, .verb = 0.2f}, 1);
            break;
        case SOUND_SNAKE:
            effect(&(sort_t){.level = 0.30f, .attack = 0.28f, .air = 1, .air_fall = 4.2f, .cut = 3800, .cut_to = 6800, .sweep = 2.5f, .k = 0.5f, .mode = BAND, .shake = 27, .pan = side, .verb = 0.25f, .echo = 0.15f}, 1);
            effect(&(sort_t){.level = 0.26f, .attack = 0.2f, .fall = 3.2f, .tone = 1, .from = 98 * a, .to = 73, .glide = 2, .push = 3, .shake = 13, .verb = 0.1f}, 1);
            break;
        case SOUND_BITE:
            for (int i = 0; i < 4; i++) {
                const float b = chance(0.7f, 1.4f);
                effect(&(sort_t){.level = 0.95f, .wait = (float)i * 0.034f * chance(0.8f, 1.2f), .attack = 0.0007f, .air = 1, .air_fall = 48, .cut = 2600 * b / (float)(i + 1) + 500, .cut_to = 700, .sweep = 20, .k = 0.45f, .mode = BAND, .grit = 420, .tone = 0.3f, .fall = 60, .from = 340 * b, .to = 120, .glide = 50, .push = 2, .pan = chance(-0.3f, 0.3f), .verb = 0.08f}, i == 0 ? 1 : 0.7f);
            }
            break;
        case SOUND_FOUND: {  // something shines in the earth
            static const uint8_t up[6] = {74, 79, 83, 86, 93, 98};
            for (int i = 0; i < 6; i++) bell(pitch[up[i]], i == 4 ? 0.1f : 0.075f, (float)i * 0.085f + (i > 3 ? 0.06f : 0), (float)(i % 3 - 1) * 0.4f);
            effect(&(sort_t){.level = 0.02f, .attack = 0.5f, .air = 1, .air_fall = 3, .cut = 5000, .cut_to = 9500, .sweep = 2, .k = 0.3f, .mode = BAND, .grit = 60, .verb = 0.6f, .echo = 0.3f}, 1);
            break;
        }
        case SOUND_BURP:  // from deep down, and it opens
            effect(&(sort_t){.level = 0.5f, .attack = 0.03f, .fall = 4.5f, .tone = 1, .from = 92 * a, .to = 58 * a, .glide = 4, .push = 4, .air = 0.35f, .air_fall = 5, .cut = 260, .cut_to = 900, .sweep = 5, .k = 0.4f, .mode = BAND, .shake = 24, .verb = 0.25f}, 1);
            break;
        case SOUND_SLAM:  // a stone door in a hall: the speaker begins at 300 Hz, so most of it is above that
            effect(&(sort_t){.level = 1.3f, .attack = 0.0007f, .air = 1, .air_fall = 30, .cut = 1500, .cut_to = 520, .sweep = 30, .k = 0.6f, .mode = BAND, .verb = 1.6f, .echo = 0.3f}, 1);
            effect(&(sort_t){.level = 0.52f, .attack = 0.0012f, .fall = 7, .tone = 1, .from = 780, .to = 350, .glide = 30, .push = 3, .verb = 1.5f, .echo = 0.5f}, 1);
            effect(&(sort_t){.level = 0.40f, .attack = 0.0015f, .fall = 7, .tone = 1, .from = 260, .to = 58, .glide = 22, .push = 2.4f, .verb = 0.2f}, 1);
            effect(&(sort_t){.level = 0.10f, .wait = 0.02f, .attack = 0.01f, .fall = 1.9f, .tone = 1, .from = 428, .to = 415, .glide = 2, .push = 1.5f, .shake = 5, .verb = 1.5f}, 1);
            effect(&(sort_t){.level = 0.28f, .wait = 0.03f, .attack = 0.03f, .air = 1, .air_fall = 1.6f, .cut = 900, .cut_to = 380, .sweep = 2, .k = 0.5f, .mode = BAND, .verb = 1.5f}, 1);
            effect(&(sort_t){.level = 0.13f, .wait = 0.35f, .attack = 0.05f, .air = 1, .air_fall = 2.6f, .cut = 3000, .cut_to = 1500, .sweep = 3, .k = 0.6f, .mode = BAND, .grit = 45, .pan = 0.3f, .verb = 0.5f}, 1);  // dust
            break;
        case SOUND_DROP: effect(&(sort_t){.level = 0.11f, .attack = 0.002f, .fall = 24, .tone = 1, .from = 610, .to = 1100, .glide = 26, .push = 0.9f, .pan = -0.5f, .echo = 0.5f, .verb = 1.2f}, 1); break;
        default: break;
    }
    flash[s] = 1;
}
static void effects(float dt) {
    static const float apart[SOUNDS] = {0.02f, 0.05f, 0.15f, 0.075f, 0.08f, 0.9f, 0.09f, 0.4f, 0.5f, 1, 0.2f};
    for (int s = 0; s < SOUNDS; s++) {
        since[s] += dt;
        const unsigned n = __atomic_load_n(&asks[s], __ATOMIC_RELAXED);
        if (n == done[s] || since[s] < apart[s]) continue;  // too soon: it sounds a bit later
        done[s]  = n;
        since[s] = 0;
        make_effect(s);
    }
}

// --- The whole
static float    gain = 1, dc_l, dc_r, quiet, breath;
static unsigned lights;
static bool     made;

static void start(void) {
    for (int i = 0; i <= 1024; i++) {
        const float a = TAU * (float)i / 1024;
        sines[i]      = sinf(a);
    }
    // saws with their corners off; one with more corner, for low notes
    for (int i = 0; i < 2048; i++) {
        for (int k = 1; k <= 22; k++) saws[i] += wave(sines, (uint32_t)(i * k) << 21) * 0.62f / (float)k * (1 - (float)(k * k) / 600);
        for (int k = 1; k <= 90; k++) edges[i] += wave(sines, (uint32_t)(i * k) << 21) * 0.62f / (float)k * (1 - (float)(k * k) / 9000);
    }
    for (int i = 0; i < 128; i++) pitch[i] = 440 * powf(2, (float)(i - 69) / 12);
    echo_l = plat_alloc(ECHO * sizeof(int16_t));
    echo_r = plat_alloc(ECHO * sizeof(int16_t));
    for (int i = 0; i < 4; i++) line[i] = plat_alloc(LINE * sizeof(float));
    made = true;
}
static void forget(void) {
    memset(hits, 0, sizeof(hits));
    memset(bells, 0, sizeof(bells));
    memset(&bass, 0, sizeof(bass));
    memset(leads, 0, sizeof(leads));
    memset(chips, 0, sizeof(chips));
    memset(pads, 0, sizeof(pads));
    memset(echo_l, 0, ECHO * sizeof(int16_t));
    memset(echo_r, 0, ECHO * sizeof(int16_t));
    for (int i = 0; i < 4; i++) memset(line[i], 0, LINE * sizeof(float)), damp[i] = 0;
    memset(smear, 0, sizeof(smear));
    memset(&pad_l, 0, sizeof(pad_l));
    memset(&pad_r, 0, sizeof(pad_r));
    for (int t = 0; t < TRACKS; t++) track[t].p.len = 0, track[t].mine = false, glow[t] = 0;
    wet_l = wet_r = wet_l0 = wet_r0 = low_l = low_r = dc_l = dc_r = pop_l = pop_r = pump = 0;
    level = step = 0, bar = song_bar = -1;
    music = 1, turned = 0;
    left  = 0;
    bpm = TEMPO, swing = SWING / 100.0f, hand = -1;
    running  = false;
    now_beat = now_step = now_bar = -1;
}
static float piece(int n) {
    const float dt = (float)n * per;
    memset(dry_l, 0, sizeof(dry_l));
    memset(dry_r, 0, sizeof(dry_r));
    memset(to_echo, 0, sizeof(to_echo));
    memset(to_verb, 0, sizeof(to_verb));

    // the filters: by hand, as the song says, or on their own
    if ((lfo += dt * bpm / (240 * 8)) >= 1) lfo -= 1;
    const section_t* s    = section();
    float            goal = 0.45f + 0.2f * wave(sines, (uint32_t)(lfo * 4294967040.0f));
    if (hand >= 0) goal = hand;
    else if (s != NULL) goal = ((float)s->from + (float)(s->to - s->from) * ((float)(song_bar % 8) + (float)step / 16) / 8) / 100;
    bright += (goal - bright) * 5 * dt;

    pump -= pump * 8.5f * dt;
    duck += (1 - 0.62f * pump - duck) * (dt * 350 < 1 ? dt * 350 : 1);
    for (int i = 0; i < H_FREE; i++)
        if (hits[i].on) hit_make(&hits[i], n, dt, duck);
    for (int i = 0; i < BELLS; i++) bell_make(&bells[i], n, dt, 0.5f + 0.5f * duck);
    voice_make(&bass, &bass_is, edges, n, dt, duck, 0);
    voice_make(&leads[0], &lead_is, saws, n, dt, 0.6f + 0.4f * duck, 0);
    voice_make(&leads[1], &under_is, saws, n, dt, 0.5f + 0.5f * duck, 0);
    voice_make(&chips[0], &chip_is, saws, n, dt, duck, -0.45f);
    voice_make(&chips[1], &chip_is, saws, n, dt, duck, 0.45f);
    pad_make(n, dt, duck);
    if (night != 0) music -= music * (dt * 90 < 1 ? dt * 90 : 1);  // at once, and back in a tenth of a second
    else if (music < 1) music = music + dt * 10 < 1 ? music + dt * 10 : 1;
    if (music < 1)
        for (int i = 0; i < n; i++) dry_l[i] *= music, dry_r[i] *= music, to_echo[i] *= music, to_verb[i] *= music;
    for (int i = H_FREE; i < HITS; i++)
        if (hits[i].on) hit_make(&hits[i], n, dt, duck);
    int three = (int)(rate * 22.5f / bpm);
    while (three > ECHO - 8) three /= 2;
    rooms_make(n, three);
    float top = 0;
    for (int i = 0; i < n; i++) {
        pop_l *= 0.97f, pop_r *= 0.97f;
        const float l = dry_l[i] * 0.85f + pop_l, r = dry_r[i] * 0.85f + pop_r;
        dc_l += (l - dc_l) * 0.0032f, dc_r += (r - dc_r) * 0.0032f;  // nothing below 25 Hz
        dry_l[i]      = l - dc_l;
        dry_r[i]      = r - dc_r;
        const float a = fabsf(dry_l[i]), b = fabsf(dry_r[i]);
        top           = a > top ? a : top;
        top           = b > top ? b : top;
    }
    return top;
}
static inline int16_t last(float x) {  // straight to 0.8, then round; never over
    const float a = fabsf(x);
    if (a > 0.8f) {
        const float u = (a - 0.8f) * 5, y = 0.8f + 0.18f * u / (1 + u);
        x             = x < 0 ? -y : y;
    }
    return (int16_t)(x * 32767);
}
void sound_mix(int16_t* stereo, int frames, int hz) {
    if (!made) start();
    rate = (float)hz, per = 1 / rate;
    const float all  = (float)frames * per;
    const bool  ends = hush;
    float       fade = 1;
    effects(all);
    for (int at = 0; at < frames;) {
        if (!running && asked && !ends) running = true, step = 0, left = 0, bar = -1;
        while (running && left < 0.5f) play_step();
        int n = frames - at < SEG ? frames - at : SEG;
        if (running && left < (float)n) n = (int)(left + 0.5f);
        if (running) left -= (float)n;
        if (!running && quiet > 5 && !asked) {  // nothing sounds
            memset(stereo + 2 * at, 0, (size_t)(frames - at) * 4);
            bool any = false;
            for (int i = 0; i < HITS; i++) any |= hits[i].on;
            for (int i = 0; i < BELLS; i++) any |= bells[i].amp > 0;
            if (!any) break;
            quiet = 0;
        }
        const float top = piece(n);
        quiet           = top < 0.0003f ? quiet + (float)n * per : 0;
        // the piece is there before it is heard: turn down in time
        const float to = top * gain > 0.85f ? 0.85f / top : gain + (1 - gain) * 4 * (float)n * per;
        const float d = (to - gain) / (float)n, f = ends ? 1 / (float)frames : 0;
        const float side = swapped ? 1 : 0;
        if (turned != side) turned += turned < side ? 0.02f : -0.02f, turned = fabsf(turned - side) < 0.02f ? side : turned;
        if (turned > 0)
            for (int i = 0; i < n; i++) {
                const float way = (dry_r[i] - dry_l[i]) * turned;
                dry_l[i] += way, dry_r[i] -= way;
            }
        for (int i = 0; i < n; i++) {
            gain += d, fade -= f;
            stereo[2 * (at + i)]     = last(dry_l[i] * gain * fade);
            stereo[2 * (at + i) + 1] = last(dry_r[i] * gain * fade);
        }
        gain = to;
        at += n;
    }
    if (ends) forget(), hush = false;
    if (running) {
        int b = (int)(((float)((step + 15) % 4) + 1 - left / length) * 64);
        now_beat = b < 0 ? 0 : b > 255 ? 255 : b;
    }
    for (int t = 0; t < TRACKS; t++) glow[t] *= 1 - 7 * all, now_glow[t] = (uint8_t)(glow[t] * 255);
    for (int s = 0; s < SOUNDS; s++) flash[s] *= 1 - (s == SOUND_FOUND || s == SOUND_SNAKE ? 2.2f : 9) * all;
    if ((breath += all * 0.16f) >= 1) breath -= 1;
    lights++;
}

// --- The light: each track has its place and its colour; the kick is all of them
uint32_t sound_led(int led) {
    static const struct {
        uint8_t track, r, g, b;
    } is[] = {
        {T_KICK, 90, 26, 0},  {T_SNARE, 70, 40, 60}, {T_CLAP, 80, 20, 50}, {T_HAT, 18, 26, 34}, {T_DROP, 0, 50, 80}, {T_BASS, 12, 70, 10},
        {T_ARP, 10, 30, 80},  {T_LEAD, 90, 62, 0},   {T_LEAD2, 60, 34, 0}, {T_BELL, 50, 70, 60}, {T_PAD, 40, 8, 60},
    };
    static const uint8_t at[TRACKS] = {0, 1, 1, 2, 2, 3, 4, 5, 4, 5, 3};
    if (led < 0 || led > 5) return 0;
    if (night != 0) return night == 2 && (led == 2 || led == 3) ? 0x302C28 : 0;
    float r = 0, g = 0, b = 0;
    for (int t = 0; t < TRACKS; t++) {
        const float v = t == T_KICK ? glow[t] * (led == 0 ? 1 : 0.25f) : at[t] == led ? glow[t] * (t == T_PAD ? 0.5f : 0.8f) : 0;
        r += v * is[t].r, g += v * is[t].g, b += v * is[t].b;
    }
    if (!running) {  // asleep: one slow breath, from the one end to the other
        float p = breath - (float)led * 0.06f;
        p       = p < 0 ? p + 1 : p;
        const float v = p < 0.5f && made ? wave(sines, (uint32_t)(p * 4294967040.0f)) : 0;
        r += v * 9, g += v * 5, b += v * 1.5f;
    }
    const float key = (flash[SOUND_KEY] + flash[SOUND_ENTER]) * ((int)(done[SOUND_KEY] % 6) == led ? 22 : 3);
    r += key, g += key, b += key;
    r += flash[SOUND_ERROR] * 80 + flash[SOUND_BITE] * 90;
    const float dig = (flash[SOUND_DIG] + flash[SOUND_LAND]) * ((int)(done[SOUND_DIG] % 3) == led % 3 ? 36 : 10);
    r += dig, g += dig * 0.55f;
    const unsigned run = lights / 4 % 6;
    if (flash[SOUND_FOUND] > 0.02f) {
        const float v = flash[SOUND_FOUND] * ((lights / 3 + (unsigned)led * 5) % 7 < 2 ? 1 : 0.25f);
        r += v * (float)(shine >> 16 & 255), g += v * (float)(shine >> 8 & 255), b += v * (float)(shine & 255);
    }
    g += flash[SOUND_SNAKE] * (run == (unsigned)led ? 80 : 12);
    const uint32_t x = r > 96 ? 96 : (uint32_t)r, y = g > 96 ? 96 : (uint32_t)g, z = b > 96 ? 96 : (uint32_t)b;
    return x << 16 | y << 8 | z;
}
