// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT

#include "term.h"

#include <string.h>

#include "demo.h"
#include "plat.h"
#include "repl.h"
#include "sound.h"
#include "extmod/font_petme128_8x8.h"  // MicroPython's own: every badge's framebuf has it

#define LINE_MAX 200
#define HISTORY  16

static char cell[TERM_H][TERM_W];
static int  col, row;             // where the next character comes
static char line[LINE_MAX + 1];
static int  length, at;           // of the line, and the cursor in it
static int  first_col, first_row;  // where the line starts; first_row can be above the screen
static bool ready;
static char old[HISTORY][LINE_MAX + 1];
static int  olds, looking;        // lines kept, and how far back we look
static unsigned blink, scrolled;
static bool soon;
static int  quiet;                 // pictures since somebody typed, printed or ate

#define FADE 48
static int bright(void) {  // 0 to 16
    const int left = (soon ? 4 * FPS : 30 * FPS) + FADE - quiet;
    return left <= 0 ? 0 : left >= FADE ? 16 : left * 16 / FADE;
}
int term_bright(void) {
    return bright();
}
void term_wake(void) {
    // not at once: it comes back the way it went
    if (bright() < 16) quiet = (soon ? 4 * FPS : 30 * FPS) + (16 - bright()) * FADE / 16 - 4;
    else quiet = 0;
}
void term_hush(bool is) {
    soon = is;
}

static void newline(void) {
    col = 0;
    if (++row < TERM_H) return;
    memmove(cell[0], cell[1], sizeof(cell) - TERM_W);
    memset(cell[TERM_H - 1], ' ', TERM_W);
    row = TERM_H - 1;
    first_row--;
    scrolled++;
}
static void put(char c) {
    if (c == '\n') {
        newline();
    } else if (c >= 32 && c < 127) {
        if (col == TERM_W) newline();
        cell[row][col++] = c;
    }
}
void term_clear(void) {
    memset(cell, ' ', sizeof(cell));
    col = row = length = at = first_col = first_row = looking = 0;
    line[0] = '\0';
    ready   = false;
    quiet   = 0;
}
void term_write(const char* text, size_t len) {
    quiet = 0;
    for (size_t i = 0; i < len; i++) put(text[i]);
}
void term_prompt(bool more) {
    if (col != 0) newline();
    term_write(more ? "... " : ">>> ", 4);
    first_col = col, first_row = row;
    length = at = looking = 0;
    line[0] = '\0';
    ready   = true;
}
bool term_ready(void) {
    return ready;
}
const char* term_line(void) {
    return line;
}
// The line again, from where it starts; clears what it was longer before
static void show(int before) {
    for (;;) {
        const int top = first_row;
        row = first_row, col = first_col;
        for (int i = 0; i < length || i < before; i++) {
            if (col == TERM_W) newline();
            if (row >= 0) cell[row][col] = i < length ? line[i] : ' ';
            col++;
        }
        if (first_row == top) break;  // it scrolled: once more
    }
    const int end = first_col + length;
    row = first_row + end / TERM_W, col = end % TERM_W;
    if (end % TERM_W == 0 && end > 0) row--, col = TERM_W;
}
static void insert(char c) {
    if (length >= LINE_MAX) return;
    memmove(line + at + 1, line + at, (size_t)(length - at + 1));
    line[at++] = c;
    length++;
    show(length);
}
static void recall(int way) {
    const int to = looking + way, before = length;
    if (to < 0 || to > olds) return;
    looking = to;
    strcpy(line, to == 0 ? "" : old[olds - to]);
    length = at = (int)strlen(line);
    show(before);
}
void term_aside(const char* text, size_t len) {
    if (!ready) {
        term_write(text, len);
        return;
    }
    char      was[LINE_MAX + 1];
    const int cursor = at;
    const bool more  = first_row >= 0 && first_col == 4 && memcmp(cell[first_row], "... ", 4) == 0;
    strcpy(was, line);
    if (length == 0 && first_row >= 0) {  // over the empty prompt
        memset(cell[first_row], ' ', (size_t)first_col);
        row = first_row, col = 0;
    } else {
        show(length);  // to its end
        newline();
    }
    term_write(text, len);
    term_prompt(more);
    strcpy(line, was);
    length = (int)strlen(line), at = cursor;
    show(0);
}
void term_key(int key) {
    quiet = 0;
    if (!ready) return;
    blink = 0;
    if (key == KEY_ENTER) {
        sound_event(SOUND_ENTER);
        newline();
        ready = false;
        if (length > 0 && (olds == 0 || strcmp(old[olds - 1], line) != 0)) {
            if (olds == HISTORY) memmove(old[0], old[1], sizeof(old) - sizeof(old[0])), olds--;
            strcpy(old[olds++], line);
        }
        plat_log(">>> ", 4);
        plat_log(line, (size_t)length);
        plat_log("\n", 1);
        repl_run(line);
        return;
    }
    if (key == KEY_LEFT && at > 0) at--;
    if (key == KEY_RIGHT && at < length) at++;
    if (key == KEY_UP) recall(1);
    if (key == KEY_DOWN) recall(-1);
    if (key == KEY_BACKSPACE && at > 0) {
        // a step of four out of an indent
        const int n = at >= 4 && at % 4 == 0 && strspn(line, " ") >= (size_t)at ? 4 : 1;
        memmove(line + at - n, line + at, (size_t)(length - at + 1));
        at -= n, length -= n;
        show(length + n);
    }
    if (key == KEY_TAB) for (int i = 0; i < 4; i++) insert(' ');
    if (key >= 32 && key < 127) insert((char)key);
    sound_event(SOUND_KEY);
}
char term_at(int c, int r) {
    return c < 0 || r < 0 || c >= TERM_W || r >= TERM_H ? ' ' : cell[r][c];
}
char term_take(int c, int r) {
    const char was = term_at(c, r);
    if (was == ' ' || (ready && r >= first_row)) return ' ';
    cell[r][c] = ' ';
    return was;
}
int term_typed(void) {
    return !ready ? TERM_H : first_row < 0 ? 0 : first_row;
}
void term_cursor(int* c, int* r) {
    const int pos = first_col + at;
    *c = ready ? pos % TERM_W : col, *r = ready ? first_row + pos / TERM_W : row;
}
bool term_up(void) {
    if (!ready || first_row <= 0) return false;
    for (int c = 0; c < TERM_W; c++)
        if (cell[0][c] != ' ') return false;
    memmove(cell[0], cell[1], sizeof(cell) - TERM_W);
    memset(cell[TERM_H - 1], ' ', TERM_W);
    row--, first_row--, scrolled++;
    return true;
}
unsigned term_scrolled(void) {
    return scrolled;
}
const uint8_t* term_bits(char c) {
    return &font_petme128_8x8[(c <= 32 || c >= 127 ? 0 : c - 32) * 8];
}
void term_glyph(uint16_t* screen, char c, int x, int y, uint16_t colour) {
    if (c <= 32 || c >= 127) return;
    const uint8_t* bits = &font_petme128_8x8[(c - 32) * 8];
    for (int i = 0; i < 8; i++) {
        if (x + i < 0 || x + i >= SCREEN_W) continue;
        for (int b = bits[i], j = y; b != 0; b >>= 1, j++)
            if (b & 1 && j >= 0 && j < SCREEN_H) screen[j * SCREEN_W + x + i] = colour;
    }
}
// A glyph that is half there
static void shade(uint16_t* screen, char c, int x, int y, uint16_t colour, int part) {
    if (part == 16) {
        term_glyph(screen, c, x, y, colour);
        return;
    }
    if (c <= 32 || c >= 127) return;
    const uint8_t* bits = &font_petme128_8x8[(c - 32) * 8];
    for (int i = 0; i < 8; i++) {
        if (x + i < 0 || x + i >= SCREEN_W) continue;
        for (int b = bits[i], j = y; b != 0; b >>= 1, j++) {
            if (!(b & 1) || j < 0 || j >= SCREEN_H) continue;
            uint16_t* p = &screen[j * SCREEN_W + x + i];
            const int r = *p >> 11, g = *p >> 5 & 63, l = *p & 31;
            *p = (uint16_t)((r + ((colour >> 11) - r) * part / 16) << 11 | (g + ((colour >> 5 & 63) - g) * part / 16) << 5 | (l + ((colour & 31) - l) * part / 16));
        }
    }
}
void term_draw_typed(uint16_t* screen) {
    if (bright() < 16) return;  // it fades: what lies on it may
    for (int r = term_typed(); r < TERM_H; r++)
        for (int c = 0; c < TERM_W; c++) {
            if (cell[r][c] == ' ') continue;
            static const int8_t round[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
            for (int i = 0; i < 4; i++) term_glyph(screen, cell[r][c], c * 8 + round[i][0], r * 8 + round[i][1], 0x0000);
        }
    for (int r = term_typed(); r < TERM_H; r++)
        for (int c = 0; c < TERM_W; c++) term_glyph(screen, cell[r][c], c * 8, r * 8, r == first_row && c < 3 ? 0xFD20 : 0xFFFF);
    if (!ready || ((blink - 1) / 30 & 1)) return;
    // the cursor: what term_draw() turned around may be covered
    const int pos = first_col + at, x = pos % TERM_W * 8, y = (first_row + pos / TERM_W) * 8;
    for (int j = 0; j < 64; j++)
        if (y >= 0 && y + j / 8 < SCREEN_H) screen[(y + j / 8) * SCREEN_W + x + j % 8] = 0xFFFF;
    if (at < length) term_glyph(screen, line[at], x, y, 0x0000);
}
// It must be read on badges and names too: what lies behind the words gets dark
typedef uint32_t __attribute__((may_alias)) word_t;
static void dim(uint16_t* screen, int r, int from, int to, int part) {
    const uint32_t k = (uint32_t)(16 - part * 11 / 16);
    const int      a = from > 0 ? from * 8 - 2 : 0, b = to * 8 + 2 < SCREEN_W ? to * 8 + 2 : SCREEN_W;
    if (part == 16) {  // 5/16 of it, two pixels at a time; a and b are even
        for (int y = r * 8; y < r * 8 + 8; y++)
            for (word_t *p = (word_t*)(void*)(screen + y * SCREEN_W + a), *end = p + (b - a) / 2; p < end; p++)
                if (*p != 0) *p = (*p >> 2 & 0x39E739E7) + (*p >> 4 & 0x08610861);
        return;
    }
    for (int y = r * 8; y < r * 8 + 8; y++)
        for (uint16_t *p = screen + y * SCREEN_W + a, *end = screen + y * SCREEN_W + b; p < end; p++)
            if (*p != 0) *p = (uint16_t)(((*p & 0xF81F) * k >> 4 & 0xF81F) | ((*p & 0x07E0) * k >> 4 & 0x07E0));
}
void term_draw(uint16_t* screen) {
    const int part = bright();
    quiet++;
    if (screen == NULL) {  // a picture that is not drawn: the time goes on the same
        if (part != 0 && ready) blink++;
        return;
    }
    if (part == 0) return;
    for (int r = 0; r < TERM_H; r++)
        for (int c = 0; c < TERM_W; c++) {
            if (cell[r][c] == ' ') continue;
            const int from = c;  // one space is still a part of it, two are a hole that she ate
            while (c < TERM_W && (cell[r][c] != ' ' || (c + 1 < TERM_W && cell[r][c + 1] != ' '))) c++;
            dim(screen, r, from, c, part);
        }
    for (int r = 0; r < TERM_H; r++) {
        const bool prompt = memcmp(cell[r], ">>> ", 4) == 0 || memcmp(cell[r], "... ", 4) == 0;
        for (int c = 0; c < TERM_W; c++) {
            if (cell[r][c] == ' ') continue;
            shade(screen, cell[r][c], c * 8 + 1, r * 8 + 1, 0x0000, part);
            shade(screen, cell[r][c], c * 8, r * 8, prompt && c < 3 ? 0xFD20 : 0xE71C, part);
        }
    }
    if (!ready || (blink++ / 30 & 1) || part < 8) return;
    const int pos = first_col + at, y = (first_row + pos / TERM_W) * 8, x = pos % TERM_W * 8;
    for (int j = 0; j < 8; j++)
        for (int i = 0; i < 8; i++)
            if (y + j >= 0 && y + j < SCREEN_H) screen[(y + j) * SCREEN_W + x + i] ^= 0xFFFF;
}
