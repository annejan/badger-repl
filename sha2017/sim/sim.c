// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The SHA2017 badge on a PC: the panel, six lights, the motor. The part itself is
// the same C as on the badge. What the panel gets are the real 70 bytes for the
// register 0x32, and it plays those, a frame of 20 ms at a time. Nothing here was
// measured on a badge: the numbers marked "guess" wait for one.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "line.h"
#include "part.h"
#include "plat.h"
#include "wave.h"

#define FRAME_MS   20    // (296 + 26 lines) x 62 us
#define POWER_ON   3     // guess: frames until its voltages stand, after a rest
#define SEND_MS    5     // two memories of 4736 bytes at 20 MHz take 4 ms, then the table
#define TICK_MS    5
static float TAU_BLACK = 5.0f;  // guess: frames to 63 percent
static float TAU_WHITE = 5.6f;  // guess: white is a bit slower
#define TAU_DEEP   45.f  // guess: some grains hardly move: the ghost
#define DEEP       0.10f // guess: how much of the picture those are

// ---- the panel

static uint8_t lut[WAVE_LUT], mem_a[INK_BYTES], mem_b[INK_BYTES];
static float   grain[INK_H][INK_W], slow[INK_H][INK_W];  // 1 white, 0 black
static int     charge[INK_H][INK_W];                     // frames to black minus frames to white
static int     waits, frame_at, frames;                  // ms until the next frame is over; of the wave: now, all
static bool    powered;
static int     updates, worst_frames;

bool ink_busy(void) { return frame_at < frames; }
void ink_update(const uint8_t a[INK_BYTES], const uint8_t b[INK_BYTES], const wave_t* w, int flags) {
    if (ink_busy()) fprintf(stderr, "an update while the panel is busy\n"), exit(1);
    frames = wave_lut(w, flags, lut);
    if (frames < 0) fprintf(stderr, "a wave does not fit\n"), exit(1);
    memcpy(mem_a, a, INK_BYTES), memcpy(mem_b, b, INK_BYTES);
    frame_at = 0, waits = SEND_MS + FRAME_MS * (1 + (powered ? 0 : POWER_ON)), powered = true, updates++;
    if (frames > worst_frames) worst_frames = frames;
}
void ink_rest(void) { powered = false; }

// The voltage for a row in frame f, read from the bytes as the controller does it:
// seven groups of four phases, each group (its last byte + 1) times
static int volts(int row, int f) {
    for (int g = 0; g < 7; g++)
        for (int again = 0; again <= lut[35 + g * 5 + 4]; again++)
            for (int p = 0; p < 4; p++) {
                const int n = lut[35 + g * 5 + p];
                if (f < n) return lut[row * 7 + g] >> (3 - p) * 2 & 3;
                f -= n;
            }
    return 0;
}
static void panel_tick(void) {  // TICK_MS
    if (frame_at >= frames || (waits -= TICK_MS) > 0) return;
    waits = FRAME_MS;
    int v[4];
    for (int r = 0; r < 4; r++) v[r] = volts(r, frame_at);
    frame_at++;
    const float kb = 1 - expf(-1 / TAU_BLACK), kw = 1 - expf(-1 / TAU_WHITE), kd = 1 - expf(-1 / TAU_DEEP);
    for (int y = 0; y < INK_H; y++)
        for (int x = 0; x < INK_W; x++) {
            const int at = ink_byte(x, y), bit = ink_bit(y), push = v[(mem_a[at] & bit ? 2 : 0) + (mem_b[at] & bit ? 1 : 0)];
            if (push == 1) grain[y][x] -= grain[y][x] * kb, slow[y][x] -= slow[y][x] * kd, charge[y][x]++;
            if (push == 2) grain[y][x] += (1 - grain[y][x]) * kw, slow[y][x] += (1 - slow[y][x]) * kd, charge[y][x]--;
        }
}
static float seen(int x, int y) {
    const unsigned h = (unsigned)(x * 7919 + y * 104729) * 2654435761u;
    return grain[y][x] * (1 - DEEP) + slow[y][x] * DEEP + ((float)(h >> 24) / 255 - 0.5f) * 0.035f;
}

// ---- the lights, the motor, the cable

static uint8_t light[LEDS][4];
static bool    turning;
static float   shake;
static char    heard[64] = "", told[64] = "";
static bool    cable = true, loud = true;
static int     clock_ms;

void leds_set(const uint8_t rgbw[LEDS][4]) { memcpy(light, rgbw, sizeof(light)); }
void motor_set(bool on) { turning = on; }
void say(const char* line) {
    snprintf(told, sizeof(told), "%s", line);
    if (loud) printf("%7.2f  %s\n", clock_ms / 1000.0, line);
}

// ---- what a phone sees: 1280 x 720

#define W 1280
#define H 720
#define PX 48
#define PY 176
static uint8_t board[H][W][3], out[H][W][3];
static float   halo[260][520];
#include "../part/font_petme128_8x8.h"

static void letters(uint8_t to[H][W][3], int x, int y, const char* t, int size, int r, int g, int b) {
    for (; *t; t++, x += 8 * size)
        for (int j = 0; j < 8 * size; j++)
            for (int i = 0; i < 8 * size; i++)
                if (*t > 32 && *t < 127 && font_petme128_8x8[(*t - 32) * 8 + i / size] >> (j / size) & 1 && x + i < W && y + j < H)
                    to[y + j][x + i][0] = (uint8_t)r, to[y + j][x + i][1] = (uint8_t)g, to[y + j][x + i][2] = (uint8_t)b;
}
static void paint_board(void) {
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            const unsigned h = (unsigned)(x / 2 * 7919 + y / 2 * 104729) * 2654435761u;
            const int      n = (int)(h >> 30), far = y > PY - 14 && y < PY + 526 && x > PX - 14 && x < PX + 1198;
            board[y][x][0] = (uint8_t)(far ? 20 : 118 + n), board[y][x][1] = (uint8_t)(far ? 19 : 13 + n), board[y][x][2] = (uint8_t)(far ? 20 : 20 + n);
        }
    for (int i = 0; i < LEDS; i++)  // the cases of the lights, at their real distance: 13 mm on a screen of 67
        for (int y = 52; y < 132; y++)
            for (int x = 0; x < 80; x++) {
                const int rim = x < 5 || x > 74 || y < 57 || y > 126;
                const int at = W / 2 + (2 * i - 5) * 115 - 40 + x;
                board[y][at][0] = board[y][at][1] = (uint8_t)(rim ? 170 : 96), board[y][at][2] = (uint8_t)(rim ? 165 : 88);
            }
    letters(board, 18, 18, "SHA2017", 2, 225, 190, 190);
    for (int y = 0; y < 260; y++)
        for (int x = 0; x < 520; x++) {
            const float d = hypotf((float)x - 260, ((float)y - 92) * 1.25f);
            halo[y][x] = 0.75f * expf(-d * d / 900) + 0.34f * expf(-d / 62);
        }
}
static int bound(float v) { return v < 0 ? 0 : v > 255 ? 255 : (int)v; }
static void paint(void) {
    static uint8_t ink[INK_H][INK_W];
    static float   glow[H][W][3];
    for (int y = 0; y < INK_H; y++)
        for (int x = 0; x < INK_W; x++) ink[y][x] = (uint8_t)bound(40 + 180 * seen(x, y));
    memcpy(out, board, sizeof(out));
    for (int y = 0; y < INK_H * 4; y++)
        for (int x = 0; x < INK_W * 4; x++) {
            const int v = ink[y / 4][x / 4];
            uint8_t*  p = out[PY + y][PX + x];
            p[0] = (uint8_t)v, p[1] = (uint8_t)(v - v / 90), p[2] = (uint8_t)(v - v / 16);
        }
    memset(glow, 0, sizeof(glow));
    for (int i = 0; i < LEDS; i++) {
        const float w = light[i][3], c[3] = {light[i][0] * 4.2f + w * 2.3f, light[i][1] * 3.4f + w * 2.3f, light[i][2] * 4.2f + w * 2};
        if (c[0] + c[1] + c[2] < 1) continue;
        const int cx = W / 2 + (2 * i - 5) * 115;
        for (int y = 0; y < 260; y++)
            for (int x = 0; x < 520; x++) {
                const int u = cx - 260 + x;
                if (u < 0 || u >= W) continue;
                const float h = halo[y][x] * (y >= PY ? 0.55f : 1);
                for (int k = 0; k < 3; k++) glow[y][u][k] += c[k] * h;
            }
    }
    for (int y = 0; y < 260; y++)
        for (int x = 0; x < W; x++)
            for (int k = 0; k < 3; k++)
                {
                    const float g = glow[y][x][k], most = fmaxf(glow[y][x][0], fmaxf(glow[y][x][1], glow[y][x][2]));
                    if (most > 0.5f) out[y][x][k] = (uint8_t)bound(out[y][x][k] * expf(-(most - g) / 120) + (255 - out[y][x][k]) * (1 - expf(-g / 150)));
                }
    if (heard[0]) letters(out, 48, 698, ">", 2, 190, 120, 120), letters(out, 80, 698, heard, 2, 250, 225, 215);
    letters(out, W - 60 - 16 * (int)strlen(cable ? "power: usb" : "power: none"), 698, cable ? "power: usb" : "power: none", 2, cable ? 190 : 250, cable ? 120 : 225, cable ? 120 : 215);
    if (shake > 0.04f) {  // the whole badge moves
        static uint8_t copy[H][W][3];
        const int dx = (int)lroundf(shake * 5 * (rand() % 2 ? 1.f : -1.f)), dy = (int)lroundf(shake * 2.4f * (rand() % 2 ? 1.f : -1.f));
        memcpy(copy, out, sizeof(out));
        for (int y = 0; y < H; y++) {
            const int from = y - dy < 0 ? 0 : y - dy >= H ? H - 1 : y - dy;
            for (int x = 0; x < W; x++) {
                const int u = x - dx < 0 ? 0 : x - dx >= W ? W - 1 : x - dx;
                memcpy(out[y][x], copy[from][u], 3);
            }
        }
    }
}
void* plat_alloc(size_t size) {
    void* p = calloc(1, size);
    if (!p) exit(1);
    return p;
}
static void motor_sound(FILE* f) {  // what one hears: there is nothing else on this badge
    static double a;
    for (int i = 0; i < 48000 * FRAME_MS / 1000; i++) {
        shake += ((turning ? 1.f : 0.f) - shake) * (turning ? 0.00055f : 0.0007f);
        a += (95 + 85 * shake) / 48000.0 * 2 * M_PI;
        const short v = (short)(2600 * shake * (sin(a) + 0.5 * sin(2 * a) + 0.3 * sin(3.02 * a) + 0.15 * sin(7.1 * a)));
        if (f) fwrite(&v, 2, 1, f);
    }
}
static void save(const char* path, bool small) {
    FILE* f = fopen(path, "wb");
    if (!f) perror(path), exit(1);
    if (small) {  // the panel alone, as it is
        fprintf(f, "P5 %d %d 255\n", INK_W, INK_H);
        for (int y = 0; y < INK_H; y++)
            for (int x = 0; x < INK_W; x++) fputc(bound(40 + 180 * seen(x, y)), f);
    } else {
        paint();
        fprintf(f, "P6 %d %d 255\n", W, H), fwrite(out, sizeof(out), 1, f);
    }
    fclose(f);
}

// With the others, over two pipes: 60 times a second. INK: 30 pictures a second of 296 x 128, LIGHTS: 24 bytes to each
static int bus(char** a, FILE* sound) {
    FILE *in = fopen(a[0], "rb"), *back = fopen(a[1], "wb"), *ink = fopen(a[2], "wb"), *lights = fopen(a[3], "wb");
    if (!in || !back || !ink || !lights) return 1;
    part_start();
    event_t e;
    words_line("sleep", &e), part_event(&e);
    int ms = 0, heard_ms = 0;
    for (; !part_resting(); ms += TICK_MS) part_tick((unsigned)ms), panel_tick();
    ms += 20000;  // nobody leads over the cable any more
    for (int n = 0, end = ms, more; (more = fgetc(in)) >= 0; n++) {
        uint8_t reply[LINE_SIZE];
        int     k = 0;
        for (; more > 0; more--) {
            part_wire((uint8_t)fgetc(in));
            const int some = part_answer(reply);
            if (some > 0) k = some;
        }
        fputc(k, back), fwrite(reply, 1, (size_t)k, back), fflush(back);
        for (const int to = end + (n + 1) * 1000 / 60; ms < to; ms += TICK_MS) part_tick((unsigned)ms), panel_tick();
        for (; heard_ms + FRAME_MS <= (n + 1) * 1000 / 60; heard_ms += FRAME_MS) motor_sound(sound);
        if (n % 2) continue;
        for (int y = 0; y < INK_H; y++)
            for (int x = 0; x < INK_W; x++) fputc(bound(40 + 180 * seen(x, y)), ink);
        fwrite(light, sizeof(light), 1, lights);
    }
    return fclose(ink) | fclose(lights) | (sound ? fclose(sound) : 0);
}
static void usage(void) {
    fprintf(stderr, "usage: sim [--script FILE] [--video FILE] [--sound FILE] [--shots FOLDER MS] [--ink FOLDER MS] [--seconds N] [--ink-is TIMES] [--quiet] [--ledger]\n"
                    "Without a script somebody touches it, and it plays alone. A script has lines of \"MS what is said\"; \"unplug\" pulls the cable.\n");
    exit(2);
}
int main(int argc, char** argv) {
    const char *script = NULL, *video = NULL, *sound = NULL, *shots = NULL;
    int         every = 0, seconds = 0;
    bool        small = false, ledger = false;
    if (argc > 6 && !strcmp(argv[1], "--bus")) return bus(argv + 2, fopen(argv[6], "wb"));  // TO FROM INK LIGHTS SOUND
    for (int i = 1; i < argc; i++) {
        const bool more = i + 1 < argc;
        if (!strcmp(argv[i], "--script") && more) script = argv[++i];
        else if (!strcmp(argv[i], "--video") && more) video = argv[++i];
        else if (!strcmp(argv[i], "--sound") && more) sound = argv[++i];
        else if ((!strcmp(argv[i], "--shots") || !strcmp(argv[i], "--ink")) && i + 2 < argc) small = argv[i][2] == 'i', shots = argv[++i], every = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--seconds") && more) seconds = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--ink-is") && more) TAU_BLACK *= (float)atof(argv[++i]), TAU_WHITE *= (float)atof(argv[i]);  // slower than everybody thinks
        else if (!strcmp(argv[i], "--quiet")) loud = false;
        else if (!strcmp(argv[i], "--ledger")) ledger = true;
        else usage();
    }
    if (shots && every < FRAME_MS) usage();
    FILE *v = video ? strcmp(video, "-") ? fopen(video, "wb") : stdout : NULL, *s = sound ? fopen(sound, "wb") : NULL, *in = script ? fopen(script, "r") : NULL;
    if ((video && !v) || (sound && !s) || (script && !in)) perror("sim"), exit(1);
    if (v == stdout) loud = false;
    for (int y = 0; y < INK_H; y++)  // what some other year left on it
        for (int x = 0; x < INK_W; x++) grain[y][x] = slow[y][x] = (x / 24 + y / 24) % 2 ? 0.8f : 0.4f;
    paint_board();

    int  before = 0, alone = 0, kept = -1;
    char line[128];
    int  next = -1, at = 0, held = 0;
    part_start();
    if (!script) {  // the fossil lies there already when the film begins
        event_t e;
        words_line("sleep", &e), part_event(&e);
        do {
            part_tick((unsigned)before);
            panel_tick(), before += TICK_MS;
        } while (!part_resting());
        if (!seconds) seconds = 1000;
    }
    for (int f = 0; !seconds || f < seconds * 1000 / FRAME_MS; f++) {
        clock_ms = f * FRAME_MS;
        if (!script && !alone && clock_ms >= 2500) alone = 1, part_touch(), snprintf(heard, sizeof(heard), "(a finger)");
        while (in) {
            if (next < 0) {
                if (!fgets(line, sizeof(line), in)) {
                    fclose(in), in = NULL;
                    if (!seconds) seconds = clock_ms / 1000 + 5;
                    break;
                }
                if (sscanf(line, "%d %n", &next, &at) < 1) {
                    next = -1;
                    continue;
                }
            }
            if (clock_ms < next) break;
            static words_t w;
            event_t        e;
            char*          p = line + at;
            next = -1;
            if (sscanf(p, "pad %d", &held) == 1) {  // fingers on the arrows: 1 down, 2 right, 4 up, 8 left
                static const char* const arrow[] = {"", "v", ">", "", "^", "", "", "", "<"};
                snprintf(heard, sizeof(heard), "%s", held < 9 ? arrow[held] : "");
                continue;
            }
            if (!strncmp(p, "unplug", 6)) {
                cable = false, heard[0] = 0;
                continue;
            }
            snprintf(heard, sizeof(heard), "%.*s", (int)strcspn(p, "\r\n"), p);
            if (loud) printf("%7.2f  > %s\n", clock_ms / 1000.0, heard);
            for (; *p; p++)
                if (words_byte(&w, *p, &e)) part_event(&e);
        }
        static const char* was = "";
        if (loud && strcmp(was, part_scene())) printf("%7.2f  [%s]\n", clock_ms / 1000.0, was = part_scene());
        if (cable)
            for (int t = 0; t < FRAME_MS; t += TICK_MS) part_pad(held), part_tick((unsigned)(before + clock_ms + t)), panel_tick();
        else memset(light, 0, sizeof(light)), turning = false;
        if (!script && alone && part_alone()[0]) snprintf(heard, sizeof(heard), "%s", part_alone());
        motor_sound(s);
        if (v) paint(), fwrite(out, sizeof(out), 1, v);
        if (shots && clock_ms % every == 0) {
            char path[512];
            snprintf(path, sizeof(path), "%s/%06d.%s", shots, clock_ms, small ? "pgm" : "ppm");
            save(path, small);
        }
        if (!script && alone && kept < 0 && part_resting() && !strcmp(part_scene(), "kept")) kept = clock_ms, cable = true;
        if (kept >= 0 && clock_ms > kept + 1200) cable = false, heard[0] = 0;  // pulls it out
        if (kept >= 0 && clock_ms > kept + 6000) break;
    }
    if (ledger) {
        int low = 0, high = 0;
        long sum = 0;
        for (int i = 0; i < INK_H * INK_W; i++) {
            const int c = charge[i / INK_W][i % INK_W];
            low = c < low ? c : low, high = c > high ? c : high, sum += abs(c);
        }
        printf("updates %d, longest %d frames; charge per pixel %d to %d frames, %.1f on average; scene %s\n", updates, worst_frames, low, high, (double)sum / INK_H / INK_W, part_scene());
    }
    if (v && v != stdout) fclose(v);
    if (s) fclose(s);
    return 0;
}
