// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The desktop build: the world in a window, and a first film that types
// itself. ./badger | --shot SECONDS out.ppm | --bench

#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "grains.h"
#include "port/micropython_embed.h"

#define FPS 60
static uint16_t fb[WORLD_W * WORLD_H];
static char     heap[256 * 1024];

// What is typed, and when (seconds)
static const struct {
    float       t;
    const char* line;
} film[] = {
    {0.5f, "import world"},
    {1.0f, "world.fill(world.dirt, 0, 90, world.W, 150)"},
    {1.6f, "world.blob(world.air, 200, 170, 34)"},
    {1.8f, "for x in range(60, 360, 40): world.blob(world.air, x, 130, 9)"},
    {2.2f, "world.fill(world.air, 196, 88, 8, 60)"},
    {2.6f, "world.blob(world.sand, 200, 30, 24)"},
    {4.0f, "for x in range(40, 380, 60): world.blob(world.water, x, 20, 12)"},
    {7.0f, "world.gravity(-1)"},
    {9.0f, "world.gravity(1)"},
};
#define LINES ((int)(sizeof(film) / sizeof(film[0])))
static int typed, frame;
static void step(void) {
    for (; typed < LINES && frame >= film[typed].t * FPS; typed++) {
        printf(">>> %s\n", film[typed].line);
        mp_embed_exec_str(film[typed].line);
    }
    grains_step();
    frame++;
}

int main(int argc, char** argv) {
    int top;
    mp_embed_init(heap, sizeof(heap), &top);
    grains_clear();
    if (argc > 3 && strcmp(argv[1], "--shot") == 0) {
        while (frame < atof(argv[2]) * FPS) step();
        grains_draw(fb);
        FILE* f = fopen(argv[3], "wb");
        if (f == NULL) return 1;
        fprintf(f, "P6 %d %d 255\n", WORLD_W, WORLD_H);
        for (int i = 0; i < WORLD_W * WORLD_H; i++) fputc((fb[i] >> 11) * 255 / 31, f), fputc((fb[i] >> 5 & 63) * 255 / 63, f), fputc((fb[i] & 31) * 255 / 31, f);
        return fclose(f);
    }
    if (argc > 1 && strcmp(argv[1], "--bench") == 0) {
        const Uint64 a = SDL_GetPerformanceCounter();
        while (frame < 12 * FPS) step(), grains_draw(fb);
        printf("%.3f ms a picture: a step and the drawing\n", (double)(SDL_GetPerformanceCounter() - a) * 1000 / (double)SDL_GetPerformanceFrequency() / frame);
        return 0;
    }
    SDL_Init(SDL_INIT_VIDEO);
    SDL_Window*   win = SDL_CreateWindow(">>> badger", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, WORLD_W * 2, WORLD_H * 2, 0);
    SDL_Renderer* ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_PRESENTVSYNC);
    SDL_Texture*  tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, WORLD_W, WORLD_H);
    for (;;) {
        SDL_Event e;
        while (SDL_PollEvent(&e))
            if (e.type == SDL_QUIT || (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE)) return 0;
        step();
        grains_draw(fb);
        SDL_UpdateTexture(tex, NULL, fb, WORLD_W * 2);
        SDL_RenderCopy(ren, tex, NULL, NULL);
        SDL_RenderPresent(ren);
    }
}
