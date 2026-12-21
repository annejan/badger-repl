// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The desktop build: the demo in a window.
// ./badger | --shot SECONDS out.ppm [SECONDS out.ppm ...] | --bench | --wav SECONDS out.raw
// ./badger --run lines.txt SECONDS out.ppm ...: no film, but the lines of that
// file, each typed at once; "#wait SECONDS" lets the world run. Then as --shot,
// or --wav SECONDS out.raw: the sound from the first line on, or --video SECONDS
// pictures sound: both, as --video, for tools/video.sh
// ./badger --scene "hotel" [SECONDS out.ppm ...]: as the badge's scene.txt, one loop: the
// pictures before FROM are not drawn. With shots, those; else each second's time a picture.
// --scene "hotel" --video v.raw a.raw: from FROM on, every other picture and the sound, as --video.
// --scene "hotel" --frames: the time of each picture. BADGER_LOOK=N: the hotel drawn with space_options(N)

#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "conduct.h"
#include "demo.h"
#include "plat.h"
#include "round.h"
#include "sound.h"
#include "space.h"

#define RATE 48000
static uint16_t     fb[SCREEN_W * SCREEN_H];
static int16_t      sound[2 * RATE / FPS];
static SDL_mutex*   lock;
static void         (*python)(void);

void* plat_alloc(size_t size) {
    return calloc(1, size);
}
uint32_t plat_ms(void) {
    return SDL_GetTicks();
}
void plat_sleep_ms(uint32_t ms) {
    SDL_Delay(ms);
}
bool plat_tilt(int* lean) {
    (void)lean;
    return false;
}
void plat_exit(void) {
    SDL_Event e = {.type = SDL_QUIT};
    SDL_PushEvent(&e);
}
bool plat_fade(uint16_t* to, const uint16_t* from, int w, int h, unsigned keep) {
    (void)to, (void)from, (void)w, (void)h, (void)keep;
    return false;
}
void plat_log(const char* text, size_t len) {
    fwrite(text, 1, len, stdout);
}
void plat_lock(void) {
    SDL_LockMutex(lock);
}
void plat_unlock(void) {
    SDL_UnlockMutex(lock);
}
static int SDLCALL thread(void* arg) {
    (void)arg;
    python();
    return 0;
}
void plat_thread(void (*run)(void), size_t stack) {
    python = run;
    SDL_CreateThreadWithStackSize(thread, "python", stack < 256 * 1024 ? 256 * 1024 : stack, NULL);
}

static FILE *raw, *pictures;
static void  one(void) {  // a picture and its sound
    static unsigned n;
    demo_frame(fb);
    sound_mix(sound, RATE / FPS, RATE);
    if (raw != NULL) fwrite(sound, 4, RATE / FPS, raw);
    if (pictures != NULL && n++ % 2 == 0) fwrite(fb, sizeof(fb), 1, pictures);
}
static void shot(const char* name) {
    FILE* f = fopen(name, "wb");
    if (f == NULL) exit(1);
    fprintf(f, "P6 %d %d 255\n", SCREEN_W, SCREEN_H);
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) fputc((fb[i] >> 11) * 255 / 31, f), fputc((fb[i] >> 5 & 63) * 255 / 63, f), fputc((fb[i] & 31) * 255 / 31, f);
    fclose(f);
}

int main(int argc, char** argv) {
    const char* what     = argc > 1 ? argv[1] : "";
    const bool  headless = what[0] == '-';
    SDL_Init(headless ? SDL_INIT_TIMER : SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_TIMER);
    lock = SDL_CreateMutex();
    demo_init(headless);
    if (getenv("BADGER_LOOK") != NULL) space_options((unsigned)strtoul(getenv("BADGER_LOOK"), NULL, 0));  // space.h: ways to draw the hotel for less
    if (strcmp(what, "--run") == 0 && argc > 2) {
        FILE* f = fopen(argv[2], "r");
        char  line[256];
        if (f == NULL) return 1;
        const bool wav = argc > 5 && strcmp(argv[3], "--wav") == 0, video = argc > 6 && strcmp(argv[3], "--video") == 0;
        if (wav && (raw = fopen(argv[5], "wb")) == NULL) return 1;
        if (video && ((pictures = fopen(argv[5], "wb")) == NULL || (raw = fopen(argv[6], "wb")) == NULL)) return 1;
        demo_frame(fb);
        demo_key(KEY_BACKSPACE);  // ends the film
        while (fgets(line, sizeof(line), f) != NULL) {
            int n = 6;
            if (strncmp(line, "#wait ", 6) == 0) n = (int)(atof(line + 6) * FPS);
            else {
                while (!demo_ready()) one();
                for (const char* c = line; *c; c++) demo_key(*c);
            }
            for (; n > 0; n--) one();
        }
        fclose(f);
        if (wav || video) {
            for (int n = 0; n < atof(argv[4]) * FPS; n++) one();
            return fclose(raw) | (video ? fclose(pictures) : 0);
        }
        argv++, argc--;
        what = "--shot";
    }
    if (strcmp(what, "--scene") == 0 && argc > 2) {
        float       from, to;
        int         loops;
        const char* name;
        if (!demo_stretch(argv[2], &from, &to, &loops, &name)) return 1;
        const int first = (int)(from * FPS), last = (int)(to * FPS);
        int       next  = argc > 3 && strcmp(argv[3], "--frames") == 0 ? argc : 3;
        FILE*     video = NULL;  // --video FILE SOUND: from FROM on, as --video
        if (argc > 5 && strcmp(argv[3], "--video") == 0) {
            if ((video = fopen(argv[4], "wb")) == NULL || (raw = fopen(argv[5], "wb")) == NULL) return 1;
            next = argc;
        }
        double    sum = 0, worst = 0;
        for (int n = 0; n < last; n++) {
            const Uint64 a = SDL_GetPerformanceCounter();
            demo_frame(n < first ? NULL : fb);
            const double ms = (double)(SDL_GetPerformanceCounter() - a) * 1000 / (double)SDL_GetPerformanceFrequency();
            sound_mix(sound, RATE / FPS, RATE);
            while (next + 1 < argc && (int)(atof(argv[next]) * FPS + 0.5) <= n + 1) shot(argv[next + 1]), next += 2;
            if (n < first) continue;
            if (argc > 3 && strcmp(argv[3], "--frames") == 0) printf("%.3f %.3f\n", (double)n / FPS, ms);
            if (video != NULL) fwrite(sound, 4, RATE / FPS, raw);
            if (video != NULL && (n - first) % 2 == 0) fwrite(fb, sizeof(fb), 1, video);
            sum += ms, worst = ms > worst ? ms : worst;
            if ((n + 1 - first) % FPS == 0 && argc <= 3 && video == NULL) printf("%s at %.0f s: %.3f ms, worst %.3f\n", name, (double)(n + 1) / FPS, sum / FPS, worst), sum = worst = 0;
        }
        if (video != NULL) fclose(video), fclose(raw);
        return 0;
    }
    if (strcmp(what, "--shot") == 0) {
        // one run, more pictures
        int n = 0;
        for (int i = 2; i + 1 < argc; i += 2) {
            for (; n < atof(argv[i]) * FPS; n++) demo_frame(fb), sound_mix(sound, RATE / FPS, RATE);
            shot(argv[i + 1]);
        }
        return 0;
    }
    if (strcmp(what, "--wav") == 0 && argc > 3) {  // raw: 48000 Hz, stereo, 16 bit
        FILE* f = fopen(argv[3], "wb");
        if (f == NULL) return 1;
        for (int n = 0; n < atof(argv[2]) * FPS; n++) demo_frame(fb), sound_mix(sound, RATE / FPS, RATE), fwrite(sound, 4, RATE / FPS, f);
        return fclose(f);
    }
    if (strcmp(what, "--wire") == 0 && argc > 3) {  // what the other badges are told: the frame, where the music is, the bytes
        FILE* f = fopen(argv[3], "w");
        if (f == NULL) return 1;
        for (int n = 0; n < atof(argv[2]) * FPS; n++) {
            one();
            uint8_t   tell[CONDUCT_MOST];
            const int bytes = conduct(tell);
            fprintf(f, "%d %d %d ", n, sound_step(), sound_beat());
            for (int i = 0; i < bytes; i++) fprintf(f, "%02x", tell[i]);
            fprintf(f, "\n");
        }
        return fclose(f);
    }
    if (strcmp(what, "--bus") == 0 && argc > 4) {  // SECONDS out.raw out.s16 [TO FROM]...: with the other badges' programs, over two pipes to each. tools/all.sh
        FILE *f = fopen(argv[3], "wb"), *to[4], *from[4];
        int   others = 0;
        if (f == NULL || (raw = fopen(argv[4], "wb")) == NULL) return 1;
        for (int i = 5; i + 1 < argc && others < 4; i += 2, others++)
            if ((to[others] = fopen(argv[i], "wb")) == NULL || (from[others] = fopen(argv[i + 1], "rb")) == NULL) return 1;
        for (int n = 0; n < atof(argv[2]) * FPS; n++) {
            one();
            if (n % 2 == 0) fwrite(fb, sizeof(fb), 1, f);
            uint8_t   tell[CONDUCT_MOST];
            const int bytes = conduct(tell);
            for (int i = 0; i < others; i++) fputc(bytes, to[i]), fwrite(tell, 1, (size_t)bytes, to[i]), fflush(to[i]);
            for (int i = 0; i < others; i++)
                for (int k = fgetc(from[i]); k > 0; k--) {
                    const int in = fgetc(from[i]);
                    plat_lock(), round_byte((uint8_t)in), plat_unlock();
                }
        }
        return fclose(f) | fclose(raw);
    }
    if (strcmp(what, "--video") == 0 && argc > 4) {  // every other picture, rgb565, and the sound: tools/video.sh
        FILE* f = fopen(argv[3], "wb");
        if (f == NULL || (raw = fopen(argv[4], "wb")) == NULL) return 1;
        for (int n = 0; n < atof(argv[2]) * FPS; n++) {
            one();
            if (n % 2 == 0) fwrite(fb, sizeof(fb), 1, f);
        }
        return fclose(f) | fclose(raw);
    }
    if (strcmp(what, "--bench") == 0) {
        const Uint64 a = SDL_GetPerformanceCounter();
        for (int n = 0; n < 30 * FPS; n++) demo_frame(fb);
        printf("%.3f ms a picture\n", (double)(SDL_GetPerformanceCounter() - a) * 1000 / (double)SDL_GetPerformanceFrequency() / (30 * FPS));
        return 0;
    }
    SDL_Window*       win  = SDL_CreateWindow(">>> badger", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, SCREEN_W * 2, SCREEN_H * 2, 0);
    SDL_Renderer*     ren  = SDL_CreateRenderer(win, -1, SDL_RENDERER_PRESENTVSYNC);
    SDL_Texture*      tex  = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, SCREEN_W, SCREEN_H);
    SDL_AudioSpec     spec = {.freq = RATE, .format = AUDIO_S16SYS, .channels = 2, .samples = 1024};
    SDL_AudioDeviceID dev  = SDL_OpenAudioDevice(NULL, 0, &spec, NULL, 0);
    SDL_PauseAudioDevice(dev, 0);
    SDL_StartTextInput();
    Uint64 next = SDL_GetTicks64();
    for (;;) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) return 0;
            if (e.type == SDL_TEXTINPUT)
                for (const char* c = e.text.text; *c; c++)
                    if (*c > 0) demo_key(*c);
            if (e.type == SDL_KEYUP) {
                const SDL_Keycode up = e.key.keysym.sym;
                if (up == SDLK_LEFT) demo_key(KEY_LEFT + KEY_LET_GO);
                if (up == SDLK_RIGHT) demo_key(KEY_RIGHT + KEY_LET_GO);
                if (up == SDLK_UP) demo_key(KEY_UP + KEY_LET_GO);
                if (up == SDLK_DOWN) demo_key(KEY_DOWN + KEY_LET_GO);
            }
            if (e.type != SDL_KEYDOWN) continue;
            const SDL_Keycode k = e.key.keysym.sym;
            if (k == SDLK_ESCAPE) return 0;
            if (k == SDLK_RETURN) demo_key(KEY_ENTER);
            if (k == SDLK_BACKSPACE) demo_key(KEY_BACKSPACE);
            if (k == SDLK_TAB) demo_key(KEY_TAB);
            if (k == SDLK_LEFT) demo_key(KEY_LEFT);
            if (k == SDLK_RIGHT) demo_key(KEY_RIGHT);
            if (k == SDLK_UP) demo_key(KEY_UP);
            if (k == SDLK_DOWN) demo_key(KEY_DOWN);
            if (k == SDLK_F1) demo_key(KEY_FILM);
            if (k == SDLK_c && (e.key.keysym.mod & KMOD_CTRL)) demo_key(KEY_BREAK);
        }
        demo_frame(fb);
        // as much as was played: the screen's rate and the sound's are never the same
        if (dev == 0) sound_mix(sound, RATE / FPS, RATE);
        while (dev != 0 && SDL_GetQueuedAudioSize(dev) < RATE * 4 / 20) sound_mix(sound, RATE / FPS, RATE), SDL_QueueAudio(dev, sound, sizeof(sound));
        SDL_UpdateTexture(tex, NULL, fb, SCREEN_W * 2);
        SDL_RenderCopy(ren, tex, NULL, NULL);
        SDL_RenderPresent(ren);
        next += 1000 / FPS;
        const Uint64 now = SDL_GetTicks64();
        if (next > now) SDL_Delay((Uint32)(next - now));
        else next = now;
    }
}
