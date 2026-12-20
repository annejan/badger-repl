// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// What happens when: the film that types itself, the camera, and the order in
// which things move and are drawn.

#include "demo.h"

#include <string.h>

#include "badger.h"
#include "cave.h"
#include "plat.h"
#include "repl.h"
#include "snake.h"
#include "sound.h"
#include "space.h"
#include "term.h"

#define AGAIN (90 * FPS)  // nobody typed for so long: the film again

// The film: each line is typed, and really runs. Then it waits until what must
// come has come, but not longer than PATIENCE, and then a rest, in seconds
#define PATIENCE (60 * FPS)
static bool say_is_eaten(void) {
    return !repl_whole("say");
}
static bool flat(void) {
    return !space_on();
}
static const struct {
    const char* line;
    float       rest;
    bool (*until)(void);
    int song;  // without Python: she may have eaten the word
} film[] = {
    {"import world, beat", 0.5f, NULL, 0},
    {"world.hotel()", 5, NULL, 0},
    {"beat.song(1)", 2, NULL, 0},
    {"world.let_go()", 5, NULL, 0},
    {"world.years()", 3, NULL, 0},
    {"b = Badger()", 3, badger_cosy, 0},
    {"b.say('treasure?')", 5, NULL, 0},
    {"beat.song(2)", 1, NULL, 0},
    {"b.dig()", 1, badger_resting, 0},
    {"beat.song(3)", 5, badger_cosy, 0},
    {"import snake", 1, say_is_eaten, 0},  // she says hello to him, and then she is hungry
    {"b.say('hello, snek')", 9, NULL, 0},
    {"snake.feed('MADE OF CODE SINCE 2017')", 9, NULL, 0},
    {"snake.friend()", 18, snake_rides, 1},  // the first badge wakes up
    {"world.dimensions(3)", 0, flat, 3},
};
#define LINES ((int)(sizeof(film) / sizeof(film[0])))

static bool     headless, playing;
static int      at, letter, rest, idle, waited;
static int      goal, camera16;  // the camera, in sixteenths of a row
static unsigned frame;

static void film_start(void) {
    playing = true;
    term_hush(true);
    at = letter = idle = waited = 0;
    rest               = FPS;
    grains_clear();
    goal = camera16 = 0;
    space_reset();
    repl_reset();
}
void demo_init(bool no_window) {
    headless = no_window;
    grains_init();
    space_init();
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
        term_hush(false);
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
    if (letter == 0 && at > 0 && film[at - 1].until != NULL && waited < PATIENCE) {
        waited = film[at - 1].until() ? PATIENCE : waited + 1;
        return;
    }
    if (rest > 0) {
        rest--;
        return;
    }
    if (at == LINES) {
        playing = false;
        sound_song(1);  // she may have eaten the word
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
    if (film[at].song > 0) sound_song(film[at].song);
    letter = waited = 0;
    at++;
}
void demo_frame(uint16_t* screen) {
    while (headless && repl_busy()) plat_sleep_ms(1);
    plat_lock();
    frame++;
    film_step();
    if (space_on()) {  // the flat world stands still
        space_step();
        if (screen != NULL && space_on()) {
            space_draw(screen, camera16 / 16);
            term_draw(screen);
            plat_unlock();
            return;
        }
    }
    const int way = goal * 16 - camera16;
    camera16 += way / 16 != 0 ? way / 16 : way > 0 ? 1 : way < 0 ? -1 : 0;
    const int camera = camera16 / 16;
    grains_step(camera);
    cave_step(camera);
    badger_step();
    snake_step();
    cave_wake(snake_rides() && camera + SCREEN_H == WORLD_H);
    if (screen != NULL) {
        const int shaken = camera + snake_tremble(), seen = shaken > WORLD_H - SCREEN_H ? camera : shaken;
        grains_draw(screen, seen);
        cave_badge(screen, seen);
        badger_draw(screen, seen);
        term_draw(screen);
        snake_draw(screen, seen);
        cave_draw(screen, seen);
    }
    plat_unlock();
}
