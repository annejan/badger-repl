// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// What happens when: the film that types itself, the camera, and the order in
// which things move and are drawn.

#include "demo.h"

#include <string.h>

#include "badger.h"
#include "plat.h"
#include "repl.h"
#include "snake.h"
#include "sound.h"
#include "term.h"

#define AGAIN (90 * FPS)  // nobody typed for so long: the film again

// The film: each line is typed, and really runs. Then a rest, in seconds
static const struct {
    const char* line;
    float       rest;
} film[] = {
    {"import world, beat", 0.5f},
    {"world.hotel()", 5},
    {"beat.song(1)", 2},
    {"world.let_go()", 5},
    {"world.years()", 3},
    {"b = Badger()", 4},
    {"b.say('treasure?')", 4},
    {"beat.song(2)", 1},
    {"b.dig()", 14},
    {"beat.song(3)", 18},
    {"import snake", 12},
    {"b.say('hello, snek')", 10},
    {"snake.feed('MADE OF CODE SINCE 2017')", 10},
};
#define LINES ((int)(sizeof(film) / sizeof(film[0])))

static bool     headless, playing;
static int      at, letter, rest, idle;
static int      goal, camera16;  // the camera, in sixteenths of a row
static unsigned frame;

static void film_start(void) {
    playing = true;
    at = letter = idle = 0;
    rest               = FPS;
    grains_clear();
    goal = camera16 = 0;
    repl_reset();
}
void demo_init(bool no_window) {
    headless = no_window;
    grains_init();
    film_start();
    repl_start();
}
void demo_look(int y) {
    goal = y < 0 ? 0 : y > WORLD_H - SCREEN_H ? WORLD_H - SCREEN_H : y;
}
int demo_camera(void) {
    return camera16 / 16;
}
void demo_key(int key) {
    plat_lock();
    idle = 0;
    if (key == KEY_FILM) {
        film_start();
    } else {
        if (playing) {  // somebody wants to type: the prompt is theirs
            playing = false;
            while (letter > 0) term_key(KEY_BACKSPACE), letter--;
        }
        if (key == KEY_BREAK) repl_interrupt();
        else term_key(key);
    }
    plat_unlock();
}
bool demo_ready(void) {
    plat_lock();
    const bool is = term_ready() && !repl_busy();
    plat_unlock();
    return is;
}
static void film_step(void) {
    if (!playing) {
        if (++idle > AGAIN) film_start();
        return;
    }
    if (!term_ready() || repl_busy()) return;
    if (rest > 0) {
        rest--;
        return;
    }
    if (at == LINES) {
        playing = false;
        return;
    }
    if (frame % 4 != 0) return;
    const char c = film[at].line[letter];
    if (c != '\0') {
        term_key(c);
        letter++;
        return;
    }
    term_key(KEY_ENTER);
    rest   = (int)(film[at].rest * FPS);
    letter = 0;
    at++;
}
void demo_frame(uint16_t* screen) {
    while (headless && repl_busy()) plat_sleep_ms(1);
    plat_lock();
    frame++;
    film_step();
    const int way = goal * 16 - camera16;
    camera16 += way / 16 != 0 ? way / 16 : way > 0 ? 1 : way < 0 ? -1 : 0;
    const int camera = camera16 / 16;
    grains_step(camera);
    badger_step();
    snake_step();
    if (screen != NULL) {
        const int shaken = camera + snake_tremble(), seen = shaken > WORLD_H - SCREEN_H ? camera : shaken;
        grains_draw(screen, seen);
        badger_draw(screen, seen);
        term_draw(screen);
        snake_draw(screen, seen);
    }
    plat_unlock();
}
