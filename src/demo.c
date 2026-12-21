// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// What happens when: the film that types itself, the camera, and the order in
// which things move and are drawn.

#include "demo.h"

#include <stdio.h>
#include <string.h>

#include "badger.h"
#include "cave.h"
#include "critter.h"
#include "fault.h"
#include "finale.h"
#include "fun.h"
#include "plat.h"
#include "play.h"
#include "repl.h"
#include "ride.h"
#include "round.h"
#include "score.h"
#include "show.h"
#include "snake.h"
#include "sound.h"
#include "space.h"
#include "term.h"
#include "wake.h"

#define AGAIN (45 * FPS)  // nobody typed for so long: the film again. After somebody did, twice as long
#define ALONE (24 * FPS)  // and before that: she types. The first badge is awake then, and said "your turn"

// The film: each line is typed, and really runs. Then it waits until what must
// come has come, but not longer than PATIENCE, and then a rest, in seconds
#define PATIENCE (60 * FPS)
static bool say_is_eaten(void) {
    return !repl_whole("say");
}
static bool flown(void) {  // the hotel is below us: on that she types the end
    return !space_on() || space_rests();
}
static bool ended;  // the end was really there, all of it
static bool the_end(void) {
    if (finale_on()) ended = true, finale_last();
    return !finale_on();
}
static bool arrived(void) {  // in the last cave. Something stopped him on the way: he goes on
    int x, y;
    if (!badger_where(&x, &y)) return true;
    if (!badger_resting()) return false;
    if (y < CAVE_TOP && grains_gravity_now() > 0) badger_dig(0, -1);
    return y >= CAVE_TOP;
}
static bool far_down(void) {  // past the lake of 2022
    int x, y;
    return arrived() || (badger_where(&x, &y) && y > 664);
}
static bool say_is_back(void) {
    return repl_whole("say") && fun_spoke();
}
static const struct {
    const char* line;
    float       rest;
    bool (*until)(void);
    int  song;   // without Python: she may have eaten the word
    bool round;  // only when there are other badges
} film[] = {
    {"import world, beat", 0.5f, NULL, 0, false},
    {"world.hotel()", 2.5f, NULL, 0, false},
    {"beat.song(1)", 1.5f, NULL, 0, false},
    {"world.let_go()", 3, NULL, 0, false},
    {"world.years()", 2, NULL, 0, false},
    {"b = Badger()", 1, badger_resting, 0, false},
    {"[b] * 3", 0.5f, fun_noticed, 0, false},  // and a mushroom
    {"b.say('treasure?')", 3, NULL, 0, false},
    {"beat.song(2)", 0.5f, NULL, 0, false},
    {"b.dig()", 0, far_down, 0, false},
    {"beat.stop()", 0, fun_waited, 0, false},
    {"beat.song(3)", 1.5f, arrived, 0, false},
    {"b.say('treasure!')", 4, NULL, 0, false},
    {"b.visit()", 1, round_back, 0, true},
    {"import snake", 1, say_is_eaten, 0, false},  // she says hello to him, and then she is hungry
    {"b.say('hello, snek')", 4, NULL, 0, false},
    {"snake.burp()", 4, say_is_back, 0, false},
    {"snake.feed('MADE OF CODE SINCE 2017')", 7, NULL, 0, false},
    {"snake.friend()", 18, snake_rides, 1, false},  // the first badge wakes up
    {"world.dimensions(3)", 0, flown, 3, false},
    {"world.the_end()", 0, the_end, 0, false},
};
#define LINES ((int)(sizeof(film) / sizeof(film[0])))

static bool     headless, playing;
static int      at, letter, rest, idle, waited, calm;
static int      goal, camera16;  // the camera, in sixteenths of a row
static unsigned frame;
static bool     somebody;        // typed, since the film began
static bool     hers;            // the last line was hers: its error stays words (fault.c is for people)
static bool     comes;           // she is on her way to the prompt, or there
static bool     follows;         // the sand, how the badge is held
static int      pecked, pause;   // her own line: so many letters are there; frames to the next one
static uint16_t* spare;          // a picture that nobody sees: for one that is left out

static void film_start(void) {
    playing = true;
    term_hush(true);
    at = letter = idle = waited = pecked = pause = 0;
    somebody = comes = ended = false;
    rest               = FPS;
    grains_clear();
    show_reset();
    follows = false;
    goal = camera16 = 0;
    space_reset();
    play_reset();
    round_reset();
    finale_reset();
    repl_reset();
}
void demo_init(bool no_window) {
    headless = no_window;
    spare    = plat_alloc(SCREEN_W * SCREEN_H * 2);
    grains_init();
    show_init();
    space_init();
    play_init();
    finale_init();
    film_start();
    repl_start();
}
void demo_headless(bool no_window) {
    headless = no_window;
}
bool demo_stretch(const char* text, float* from, float* to, int* loops, const char** name) {
    static const struct {
        const char* name;
        float       from, to;
    } known[] = {
        {"tunnel", 151, 168},  // the dive at its end, the tunnel, and the hotel begins
        {"hotel", 166, 186},   // the end of the tunnel, the flight around it (167.5 to 180.5), the end begins
        {"end", 180, 240},     // world.the_end(), all of it, and the film again
    };
    char  word[16] = "";
    int   used     = 0;
    float a = -1, b = -1;
    *loops = 3, *name = "film";
    if (sscanf(text, " %15[a-z]%n", word, &used) == 1) {
        int i = 0;
        while (i < (int)(sizeof(known) / sizeof(known[0])) && strcmp(word, known[i].name) != 0) i++;
        if (i == (int)(sizeof(known) / sizeof(known[0]))) return false;
        a = known[i].from, b = known[i].to, *name = known[i].name;
    }
    float     f, t;
    int       n;
    const int got = sscanf(text + used, "%f %f %d", &f, &t, &n);
    if (got >= 2) a = f, b = t;
    if (got == 3) *loops = n;
    if (got == 1 || a < 0 || b <= a || *loops < 0) return false;
    *from = a, *to = b;
    return true;
}
void demo_look(int y) {
    goal = y < 0 ? 0 : y > WORLD_H - SCREEN_H ? WORLD_H - SCREEN_H : y;
}
int demo_camera(void) {
    return camera16 / 16;
}
void demo_key(int key) {
    plat_lock();
    hers = false;
    if (ride_key(key)) {  // an arrow steers, and the prompt never sees it
        plat_unlock();
        return;
    }
    idle = 0;
    if (key == KEY_FILM) {
        film_start();
    } else if (play_key(key)) {
        somebody = true;
    } else {
        finale_stop();
        term_hush(false);
        somebody = true;
        while (pecked > 0) term_key(KEY_BACKSPACE), pecked--;  // hers: it was only to get food
        comes = false, pause = 0;
        if (!space_on()) ride_typed();
        if (playing) {  // somebody wants to type: the prompt is theirs
            playing = false;
            while (letter > 0) term_key(KEY_BACKSPACE), letter--;
        }
        if (key == KEY_BREAK) repl_interrupt();
        else term_key(key);
    }
    plat_unlock();
}
bool demo_film(void) {
    return playing;
}
bool demo_hers(void) {
    return hers;
}
bool demo_ready(void) {
    plat_lock();
    const bool is = term_ready() && !repl_busy();
    plat_unlock();
    return is;
}
// Nobody types, and she is hungry. She has learned that wrong code gives three lines of food
static void she_types(void) {
    static const char* const bad[] = {"hungry", "import food", "lunch()", "1/0"};
    static unsigned n;
    if (idle < ALONE || !term_ready() || repl_busy() || snake_length() == 0) return;
    if (pause > 0) {
        pause--;
        return;
    }
    if (!comes) {
        // something stands there already; or she is still eating
        if (term_line()[0] != '\0' || (!snake_rides() && idle < ALONE + 10 * FPS)) return;
        comes = true;
    }
    if (!snake_prompt()) return;
    const char* line = bad[n % (sizeof(bad) / sizeof(bad[0]))];
    const char  c    = line[pecked];
    snake_peck();
    term_key(c != '\0' ? c : KEY_ENTER);
    if (c != '\0') {
        pecked++;
        pause = line[pecked] == '\0' ? 40 : 9 + pecked * 7 % 8;  // with one finger, if she had one
        return;
    }
    snake_wait();
    hers = true, pecked = 0, comes = false, pause = 30 * FPS, n++;
}
// After a ride: the score, as Python says it
static bool ride_types(void) {
    const char* line = ride_line();
    if (line == NULL) return false;
    idle = 0;
    if (!term_ready() || repl_busy()) return true;
    if (pecked == 0 && term_line()[0] != '\0') {  // somebody's own line stands there
        ride_typed();
        return false;
    }
    if (frame % 4 != 0) return true;
    const char c = line[pecked];
    if (c != '\0') {
        term_key(c), pecked++;
        return true;
    }
    pecked = 0;
    ride_typed();
    term_key(KEY_ENTER);
    return true;
}
static void film_step(void) {
    if (!playing) {
        if (space_on() || play_on() || finale_on()) return;  // nothing is too late in there
        if (ride_types()) return;
        const int long_ago = ++idle - (somebody ? 2 * AGAIN : AGAIN);
        calm               = snake_rides() ? calm + 1 : 0;  // it ends with the two of them, not in the middle of her meal
        if (long_ago > 30 * FPS || (long_ago > 0 && !comes && (calm > 4 * FPS || snake_length() == 0 || long_ago > 15 * FPS))) film_start();
        else she_types();
        return;
    }
    if (!term_ready() || repl_busy()) return;
    if (letter == 0 && at > 0 && film[at - 1].until != NULL && waited < PATIENCE) {
        if (film[at - 1].round) waited = 0;  // round.c has its own patience
        waited = film[at - 1].until() ? PATIENCE : waited + 1;
        return;
    }
    if (rest > 0) {
        rest--;
        return;
    }
    if (letter == 0 && at < LINES && film[at].round && !round_there(LINE_MCH2022) && !round_there(LINE_SHA2017) && !round_there(LINE_STAR)) at++;
    if (at == LINES && ended) {  // from his dark television to a dark screen
        film_start();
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
// The sensor is slow to ask: 15 times a second, and only when somebody wants it
void demo_tilt(bool follow) {
    follows = follow;
    if (!follows) grains_lean(0);
}
static void tilt_step(void) {
    static int smooth;
    int        lean;
    if (!follows || frame % 4 != 0 || !plat_tilt(&lean)) return;
    smooth += lean * 16 - smooth / 4;  // settles at 64 times as much
    grains_lean((smooth + (smooth < 0 ? -32 : 32)) / 64);
}
void demo_frame(uint16_t* screen) {
    while (headless && (repl_busy() || repl_owes()) && !play_on()) plat_sleep_ms(1);
    plat_lock();
    frame++;
    film_step();
    tilt_step();
    if (finale_on() && !finale_waits()) {  // the world and the flight stand still
        finale_step();
        if (finale_on()) {
            if (screen != NULL) finale_draw(screen);  // without the prompt: each key brings that back
            plat_unlock();
            return;
        }
    }
    const bool ends = finale_waits() && !wake_dark();  // it wants this picture
    if (ends && screen == NULL) finale_take(NULL);
    if (space_on()) {  // the flat world stands still
        space_step();
        if (space_on()) {  // a picture that is not drawn changes nothing more than one that is
            if (screen != NULL) space_draw(screen, camera16 / 16);
            term_draw(screen);
            if (ends && screen != NULL) finale_take(screen);
            plat_unlock();
            return;
        }
    }
    const int way = wake_dark() || play_still() ? 0 : goal * 16 - camera16;
    camera16 += way / 16 != 0 ? way / 16 : way > 0 ? 1 : way < 0 ? -1 : 0;
    const int camera = camera16 / 16;
    if (!wake_dark()) {
        grains_step(camera);
        cave_step(camera);
        fault_step();
        badger_step();
        critters_step();
        snake_step();
        fun_step(camera);
        show_step();
        play_step(camera);
        score_step();
        round_step();
        cave_wake(snake_rides() && camera + SCREEN_H == WORLD_H);
    }
    wake_step(camera);
    if (wake_dark()) {
        if (screen != NULL) wake_night(screen);
    } else if (screen == NULL) {  // what drawing does to the world and the time, also when the picture is left out
        const int shaken = camera + snake_tremble(), seen = shaken > WORLD_H - SCREEN_H ? camera : shaken;
        wake_draw(spare, seen);  // the badges that wake up leave grains behind
        term_draw(NULL);
        snake_draw(spare, seen);  // where she looks, and her shaking
        cave_draw(NULL, seen);
    } else {
        const int shaken = camera + snake_tremble(), seen = shaken > WORLD_H - SCREEN_H ? camera : shaken;
        grains_draw(screen, seen);
        fault_draw(screen, seen);
        cave_badge(screen, seen);
        wake_draw(screen, seen);
        badger_draw(screen, seen);
        critters_draw(screen, seen);
        show_draw(screen, seen);
        term_draw(screen);
        score_draw(screen);
        snake_draw(screen, seen);
        play_draw(screen, seen);
        cave_draw(screen, seen);
        wake_after(screen, seen);
        if (ends) finale_take(screen);
    }
    plat_unlock();
}
