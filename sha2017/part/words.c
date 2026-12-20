// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT

#include "words.h"

#include <string.h>

// A number from 0 to most at *s, or -1 where there is none; false: something else
static bool number(const char** s, int most, int* n) {
    while (**s == ' ') (*s)++;
    *n = -1;
    if (!**s) return true;
    int v = 0, digits = 0;
    for (; **s >= '0' && **s <= '9'; (*s)++, digits++) v = v * 10 + (**s - '0') > most ? most : v * 10 + (**s - '0');
    if (!digits || (**s && **s != ' ')) return false;
    *n = v;
    return true;
}
static bool nothing(const char* s) {
    while (*s == ' ') s++;
    return !*s;
}

bool words_line(const char* line, event_t* e) {
    static const struct {
        const char* name;
        word_t      word;
        int         x, t;  // the most a number may be; 0: no number
    } known[] = {
        {"hello", W_HELLO, 0, 0}, {"sleep", W_SLEEP, 0, 0}, {"dig", W_DIG, 295, 0}, {"fall", W_FALL, 295, 9999}, {"land", W_LAND, 0, 0},
        {"snek", W_SNEK, 295, 0}, {"line", W_LINE, 0, 0}, {"beat", W_BEAT, 999999, 0}, {"keep", W_KEEP, 0, 0}, {"play", W_PLAY, 0, 0},
        {"type", W_TYPE, 0, 0}, {"burrow", W_BURROW, 0, 0}, {"card", W_CARD, 0, 0},
    };
    memset(e, 0, sizeof(*e));
    e->x = e->t = -1;
    for (size_t i = 0; i < sizeof(known) / sizeof(known[0]); i++) {
        const size_t n = strlen(known[i].name);
        if (strncmp(line, known[i].name, n) || (line[n] && line[n] != ' ')) continue;
        const char* s = line + n;
        if (known[i].word == W_LINE || known[i].word == W_TYPE) {
            if (*s == ' ') s++;  // one; more are the indent of the line
            size_t k = 0;
            for (; *s && k < WORDS_TEXT; s++) e->text[k++] = *s >= 32 && *s < 127 ? *s : '?';
            while (k && e->text[k - 1] == ' ') e->text[--k] = 0;
            if (!k && known[i].word == W_LINE) return false;  // all of it can be wiped out again
        } else {
            if (known[i].x && !number(&s, known[i].x, &e->x)) return false;
            if (known[i].t && !number(&s, known[i].t, &e->t)) return false;
            if (!nothing(s)) return false;
        }
        e->word = known[i].word;
        return true;
    }
    return false;
}

bool words_byte(words_t* w, char c, event_t* e) {
    if (c == '\n' || c == '\r') {
        const bool good = !w->spoilt && w->length;
        w->line[w->length] = 0;
        w->length = 0, w->spoilt = false;
        return good && words_line(w->line, e);
    }
    if (!c || w->length == sizeof(w->line) - 1) w->spoilt = true;
    else if (!w->spoilt) w->line[w->length++] = c;
    return false;
}
