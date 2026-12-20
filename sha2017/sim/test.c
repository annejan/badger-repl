// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Without a panel: hostile lines, the 70 bytes of every wave, and the part driven by
// nonsense in all orders, with the sanitizers on.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "line.h"
#include "part.h"
#include "plat.h"
#include "waves2018.h"

static int fails;
#define CHECK(x) ((x) ? (void)0 : (void)(fails++, printf("FAIL line %d: %s\n", __LINE__, #x)))

// ---- a panel that only counts
static unsigned now, until;
static int      updates, talked;
static long     hellos;
bool ink_busy(void) { return (int)(now - until) < 0; }
void ink_update(const uint8_t a[INK_BYTES], const uint8_t b[INK_BYTES], const wave_t* w, int flags) {
    uint8_t lut[WAVE_LUT];
    int     c[4];
    CHECK(!ink_busy());
    const int n = wave_lut(w, flags, lut);
    CHECK(n > 0 && n < 120 && a && b);
    wave_charge(w, flags, c);
    for (int i = 0; i < 4; i++) CHECK(abs(c[i]) < 40);
    until = now + 5u + (unsigned)n * 20u, updates++;
}
void ink_rest(void) {}
void* plat_alloc(size_t size) { return calloc(1, size); }
void leds_set(const uint8_t rgbw[LEDS][4]) {
    long all = 0;
    for (int i = 0; i < LEDS; i++)
        for (int k = 0; k < 4; k++) all += rgbw[i][k];
    CHECK(all < 24 * 200);
}
static int humming;
void motor_set(bool on) {
    humming = on ? humming + 1 : 0;
    CHECK(humming < 100);  // never longer than two seconds
}
void say(const char* line) { talked++, hellos += !strcmp(line, "sha2017 1"); }

static void run(unsigned ms) {
    for (unsigned t = 0; t < ms; t += 5) now += 5, part_tick(now);
}
static words_t wire;
static int feed(const char* s, size_t n) {
    int     events = 0;
    event_t e;
    for (size_t i = 0; i < n; i++)
        if (words_byte(&wire, s[i], &e)) part_event(&e), events++;
    return events;
}
#define FEED(s) feed(s, sizeof(s) - 1)

static void good(const char* line, word_t word, int x, int t) {
    event_t e;
    const bool ok = words_line(line, &e);
    if (!ok || e.word != word || e.x != x || e.t != t) fails++, printf("FAIL \"%s\": %d %d %d %d\n", line, ok, (int)e.word, e.x, e.t);
}
static void bad(const char* line) {
    event_t e;
    if (words_line(line, &e)) fails++, printf("FAIL \"%s\" was taken\n", line);
}

static void send_wire(const uint8_t* m) {
    for (int i = 0; i < LINE_SIZE; i++) part_wire(m[i]);
}
int main(void) {
    event_t e;
    good("hello", W_HELLO, -1, -1), good("dig 100", W_DIG, 100, -1), good("dig", W_DIG, -1, -1), good("dig   7  ", W_DIG, 7, -1);
    good("fall 148 1200", W_FALL, 148, 1200), good("fall", W_FALL, -1, -1), good("dig 99999999999999999999", W_DIG, 295, -1);
    good("beat 2147483648", W_BEAT, 999999, -1), good("keep", W_KEEP, -1, -1), good("snek 295", W_SNEK, 295, -1), good("sleep ", W_SLEEP, -1, -1);
    bad(""), bad(" dig 1"), bad("digg 1"), bad("dig -1"), bad("dig 1x"), bad("dig 1 2"), bad("DIG 1"), bad("hello you"), bad("line"), bad("line "), bad("line    "), bad("sha2017 1"), bad("ready"), bad("keep%n%s"), bad("fall 1 2 3"), bad("dig\t5");
    CHECK(words_line("line   x = 1", &e) && !strcmp(e.text, "  x = 1"));
    CHECK(words_line("line \x1b[2J\xff\x80%s%n", &e) && !strcmp(e.text, "?[2J??%s%n"));
    CHECK(words_line("line 12345678901234567890123456789012345678901234567890", &e) && strlen(e.text) == WORDS_TEXT);

    part_start();
    CHECK(FEED("hello\r\n") == 1 && hellos == 1);
    CHECK(FEED("hel") == 0 && FEED("lo\n") == 1);
    CHECK(FEED("\n\n\r\r\n") == 0);
    CHECK(FEED("hello\0\n") == 0);
    CHECK(FEED("\0\0\0hello\nhello\n") == 1);
    {
        static char flood[200000];
        memset(flood, 'A', sizeof(flood));
        CHECK(feed(flood, sizeof(flood)) == 0 && FEED("\n") == 0 && FEED("hello\n") == 1);
        memset(flood, '\n', sizeof(flood));
        CHECK(feed(flood, sizeof(flood)) == 0);
    }
    const int before = updates;
    run(2000);
    CHECK(updates == before);  // after a start it draws nothing: the old picture stays

    uint8_t lut[WAVE_LUT];
    CHECK(wave_lut(WAVE_FULL, 0, lut) == 78 && wave_lut(WAVE_NORMAL, 0, lut) == 19 && wave_lut(WAVE_FASTER, 0, lut) == 10 && wave_lut(WAVE_FASTEST, 0, lut) == 7);
    static const wave_t long_one[16] = {{1, 1}, {1, 1}, {1, 1}, {1, 1}, {1, 1}, {1, 1}, {1, 1}, {1, 1}, {1, 1}, {1, 1}, {1, 1}, {1, 1}, {1, 1}, {1, 1}, {1, 1}, {0, 0}};
    CHECK(wave_lut(long_one, 0, lut) == -1);
    // what the 2018 firmware makes of its full wave, worked out by hand for the first two groups
    wave_lut(WAVE_FULL, 0, lut);
    CHECK(lut[0] == 0x90 && lut[14] == 0x00 && lut[15] == 0x50 && lut[35] == 23 && lut[36] == 4 && lut[40] == 11 && lut[41] == 4);

    // the story, told as the Tanmatsu would
    FEED("sleep\n"), run(5000);
    CHECK(!strcmp(part_scene(), "asleep") && part_resting());
    FEED("dig 90\ndig 100\n"), run(1500);
    CHECK(!strcmp(part_scene(), "dig"));
    FEED("fall 150 700\n"), run(600);
    CHECK(!strcmp(part_scene(), "dig"));
    run(400);
    CHECK(!strcmp(part_scene(), "break"));
    run(6000), FEED("land\n"), run(4000);
    CHECK(!strcmp(part_scene(), "dark"));
    FEED("snek 0\nline one\nline two\n"), run(30000);
    CHECK(!strcmp(part_scene(), "layers"));
    FEED("keep\n"), run(12000);
    CHECK(!strcmp(part_scene(), "kept") && part_resting());
    part_touch(), run(90000);
    CHECK(!strcmp(part_scene(), "kept") && part_resting());

    // the arrows: after the story they send him around, before it they are no business of his
    CHECK(part_pad(0) == false && part_pad(1) == true), run(200);
    CHECK(!strcmp(part_scene(), "burrow"));
    for (int i = 0; i < 40; i++) part_pad(1 << i % 4), run(700);
    CHECK(part_pad(0) == true && !strcmp(part_scene(), "burrow")), run(15000);
    CHECK(part_resting());
    const int still = updates;
    run(5000);
    CHECK(updates == still);  // what stands needs nothing
    FEED("dig 20\n"), run(1000);
    CHECK(updates > still && !part_resting());
    FEED("sleep\n"), run(6000);
    CHECK(part_pad(2) == false), run(100);
    CHECK(!strcmp(part_scene(), "asleep"));

    // typed while one looks, and then taken back
    FEED("fall 9\nland\n"), run(40000), FEED("line one\n"), run(6000);
    FEED("type a\ntype ab\n"), run(300), FEED("type abc\n"), run(1500);
    CHECK(!part_resting());
    FEED("line abc\n"), run(4000);
    CHECK(part_resting());
    FEED("type gone\n"), run(1500), FEED("type\n"), run(1500), FEED("keep\n"), run(12000);
    CHECK(!strcmp(part_scene(), "kept") && part_resting());

    // the Tanmatsu's wire: it waits for it, and it wakes up from what slams there
    uint8_t m[LINE_SIZE];
#define WIRE(WHAT, A, B, C) (line_message(m, WHAT, A, B, C), send_wire(m))
    FEED("sleep\n"), run(30000);
    CHECK(part_resting());
    const int calm = updates;
    for (int i = 0; i < 600; i++) WIRE(LINE_BEAT, i & 15, 0, 120), run(125);  // music, for over a minute
    CHECK(part_resting() && updates == calm && !strcmp(part_scene(), "asleep"));  // and no ink moves
    WIRE(LINE_EVENT, LINE_FOUND, 0, 0), run(500);
    CHECK(part_resting() && updates == calm);
    WIRE(LINE_EVENT, LINE_SLAM, 0, 0), run(3000);
    CHECK(!part_resting());
    for (int i = 0; i < 20; i++) WIRE(LINE_EVENT, LINE_SLAM, 0, 0), run(3000);  // more of it changes nothing
    run(60000);
    CHECK(!strcmp(part_scene(), "kept") && part_resting());
    // while the cable leads, a finger is only a light; later it is the visitor's again
    FEED("sleep\n"), run(12000), FEED("dig 40\n"), run(1500);
    const int theirs = updates;
    part_touch(), run(300);
    CHECK(!strcmp(part_alone(), "")), (void)theirs;
    run(60000), part_touch(), run(5000);
    CHECK(strcmp(part_alone(), "") != 0), run(90000);

    // nobody says land
    FEED("fall\n"), run(40000);
    CHECK(!strcmp(part_scene(), "page"));

    // nonsense, in every order and at every moment
    static const char* const words[] = {"hello", "sleep", "dig 0", "dig 295", "dig", "fall 0", "fall 295 300", "fall 9 9999", "land", "snek", "line >>> while True: pass", "line x", "line 0123456789012345678901234567890123456789", "beat 0", "beat 3", "keep", "play", "type >>> x", "type", "type 0123456789012345678901234567890", "burrow", "card", "rubbish"};
    srand(2017);
    const int from = updates;
    for (int i = 0; i < 6000; i++) {
        const char* w = words[rand() % (i % 3 ? 23 : 14)];
        feed(w, strlen(w)), FEED("\n");
        if (i % 7 == 0) part_pad(rand() % 3 ? 0 : rand() % 16);
        run((unsigned)(rand() % 4 ? rand() % 60 : rand() % 5000));
    }
    for (int i = 0; i < 400000; i++) {
        const char c = (char)(rand() % 5 ? "digfalnsekhoybtrp 0129\n"[rand() % 23] : rand());
        feed(&c, 1);
    }
    run(20000);
    CHECK(updates > from + 1000);
    // the clock goes round after 49 days
    while (now < 0xB0000000u) now += 0x40000000u, until = now, part_tick(now);
    now = 0xFFFFF000u, until = now, part_tick(now);
    FEED("\nsleep\n"), run(8000);
    CHECK(!strcmp(part_scene(), "asleep") && part_resting());
    printf("%s: %d updates, %d answers\n", fails ? "FAILED" : "ok", updates, talked);
    return fails != 0;
}
