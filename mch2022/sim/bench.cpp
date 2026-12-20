// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
// Plays the rest of the badge for the FPGA: the ESP32 that sends by SPI, and the
// ILI9341 that gets the pictures. Every picture must be the model's, bit for bit.
//   bench WIRE SKIP PICTURES [--ppm NUMBER out.ppm]...
// WIRE: from build/film --wire, all that the badge sends. The first SKIP pictures only go
// through the model, and then all of its memory through the SPI: so any part of the film
// can be tested. Grains move while a picture is sent, so after each picture of the film
// comes one in which nothing moves: that one is compared. Then the window is read.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include "Vboard.h"
#include "verilated.h"
extern "C" {
#include "../model/fpga.h"
}
typedef int64_t ps;  // picoseconds
static const ps US = 1000000, MS = 1000 * US, CLOCK = 16667;

static ps  now;
static int errors;
static void wrong(const char* what, long a = 0, long b = 0) {
    if (errors++ < 20) printf("WRONG at %.3f ms: %s (%ld, %ld)\n", now / 1e9, what, a, b);
}
static uint32_t dice(uint32_t n) {
    static uint32_t s = 2022;
    s ^= s << 13, s ^= s >> 17, s ^= s << 5;
    return s % n;
}

// ---- The panel, as the datasheet has it: 240 columns, 320 pages, 70 refreshes a second
struct Panel {
    static constexpr ps LINE = 27 * 1000000000000 / 615000, REFRESH = 324 * LINE;
    uint16_t seen[240][320];  // [column][page]: on the badge those are y and x
    bool     awake = false, on = false, mark = false, wr = true, reset = false;
    int      command = 0, n = 0, page = 0, column = 0, high = 0, mad = -1, bits = -1;
    long     pictures = 0, bytes = 0;
    ps       fell = 0, rose = -MS, changed = 0, reset_at = 0, reset_end = -1, slept = -MS, wake = 0, began = 0;
    ps       min_low = MS, min_high = MS, min_cycle = MS, min_setup = MS, min_ahead = MS, took = 0;
    int      bus = 0;
    ps  phase() const { return (now - wake) % REFRESH; }  // 0: the four lines of rest begin
    bool fmark() const { return awake && mark && phase() < 4 * LINE; }
    // true when a picture is complete
    bool look(const Vboard& b) {
        if (!b.rst_n != reset) {
            reset = !b.rst_n;
            if (reset) reset_at = now, awake = on = mark = false, mad = bits = -1;
            else {
                reset_end = now;
                if (now - reset_at < 10 * US) wrong("reset too short");
            }
        }
        if ((b.d | b.rs << 8) != bus) bus = b.d | b.rs << 8, changed = now;
        if (b.wr_n == wr) return false;
        wr = b.wr_n;
        if (b.cs_n) return false;
        if (!wr) {
            if (now - fell < min_cycle) min_cycle = now - fell;
            if (now - rose < min_high) min_high = now - rose;
            fell = now;
            return false;
        }
        rose = now;
        if (now - fell < min_low) min_low = now - fell;
        if (now - changed < min_setup) min_setup = now - changed;
        if (reset || reset_end < 0) wrong("a byte before the reset");
        if (now - slept < 5 * MS) wrong("a byte within 5 ms after the wake up");
        if (!b.rs) {
            if (command == 0x2c && n && n != 320 * 240 * 2) wrong("a picture of so many bytes", n);
            command = b.d, n = 0;
            if (command == 0x11) {
                if (now - reset_end < 120 * MS) wrong("wake up within 120 ms after the reset");
                awake = true, slept = wake = now;
            }
            if (command == 0x29) on = true;
            if (command == 0x2c) {
                page = column = 0, began = now;
                if (mad != 0x08 || bits != 0x55) wrong("setup", mad, bits);
                if (phase() > 2 * LINE) wrong("a picture that does not begin at the frame mark", phase() / US);
            }
            return false;
        }
        const int byte = b.d, i = n++;
        static const uint8_t window[2][4] = {{0, 0, 0, 0xef}, {0, 0, 1, 0x3f}};
        if (command == 0x36) mad = byte;
        else if (command == 0x3a) bits = byte;
        else if (command == 0x35) mark = true;
        else if (command == 0x2a || command == 0x2b) {
            if (i > 3 || window[command & 1][i] != byte) wrong("window", i, byte);
        } else if (command == 0x2c) {
            if (!(i & 1)) return high = byte, false;
            if (page >= 320) return wrong("too many bytes"), false;
            seen[column][page] = (uint16_t)(high << 8 | byte);
            if (++column < 240) return false;
            const ps ahead = (4 + page) * LINE - phase();  // until the panel shows this page
            if (ahead < min_ahead) min_ahead = ahead;
            column = 0;
            if (++page < 320) return false;
            took = now - began, pictures++;
            return true;
        }
        return false;
    }
};

// ---- The Tanmatsu on the wire: any bytes, at a rate that is a little off, on any pin; and noise
struct Wire {
    std::vector<uint8_t> said;  // that must arrive
    ps                   next = 3 * MS, bit = 8680556;
    int                  n = -1, pin = 0, byte = 0;
    long                 noise = 0;
    void step(Vboard& b) {  // called when now == next
        if (n < 0) {
            b.pmod = 255, pin = (int)dice(6);
            if (dice(12) == 0) {  // too short for a start, or low for long: no byte
                b.pmod = 255 & ~(1 << pin), noise++;
                next = now + (dice(2) ? 3 * US : 3 * MS), n = 20;
                return;
            }
            byte = (int)dice(256), n = 0, bit = 8680556 - 150000 + dice(300000);  // 1.7 % off at most
        }
        if (n == 20) b.pmod = 255, n = -1, next = now + 100 * US;
        else if (n == 10) said.push_back((uint8_t)byte), n = -1, next = now + (dice(3) ? 0 : dice(2000) * US);
        else {
            const bool high = n == 0 ? false : n == 9 ? true : byte >> (n - 1) & 1;
            b.pmod = high ? 255 : 255 & ~(1 << pin), n++, next = now + bit;
        }
    }
};

// ---- The ESP32
typedef std::vector<uint8_t> Bytes;
static model_t model;
static bool next_picture(FILE* f, std::vector<Bytes>& to) {
    for (uint32_t n; fread(&n, 4, 1, f) == 1;) {
        if (n == 0) return true;
        Bytes b(n);
        if (fread(b.data(), 1, n, f) != n) return false;
        to.push_back(b);
    }
    return false;
}
// All that the model knows, as transactions
static void all_of_it(std::vector<Bytes>& to) {
    Bytes b = {TO_GRAINS};
    auto  put = [&](std::initializer_list<int> v) { for (int i : v) b.push_back((uint8_t)i); };
    auto  flush = [&](int what) { if (b.size() > 1) to.push_back(b); b = {(uint8_t)what}; };
    for (int y = 0; y < 256; y++) {
        put({0, 0, y, 0}), b.insert(b.end(), model.grain[y], model.grain[y] + 256);
        put({1, 0, y, 64}), b.insert(b.end(), model.grain[y] + 256, model.grain[y] + 320);
        if (b.size() > 3600) flush(TO_GRAINS);
    }
    flush(TO_OVERLAY);
    for (int x = 0; x < 320; x++) {
        put({x >> 8, x, 0, 60});
        for (int y = 0; y < 240; y += 2) b.push_back((uint8_t)(model.overlay[y][x] << 4 | model.overlay[y + 1][x]));
        if (b.size() > 3600) flush(TO_OVERLAY);
    }
    flush(TO_COLOURS);
    for (int at = 0; at < AT_PALETTE + 16; at += 16) {
        put({at >> 8, at, 16});
        for (int i = 0; i < 16; i++) put({model.colours[at + i] >> 8, model.colours[at + i]});
    }
    flush(TO_SHAPE);
    b.insert(b.end(), model.shape, model.shape + SHAPE);
    flush(TO_REGISTERS);
    b.insert(b.end(), model.reg, model.reg + REGISTERS), flush(0);
}
struct Esp {
    Vboard&            b;
    FILE*              film;
    std::vector<Bytes> queue;
    size_t             at = 0, bit = 0;
    Bytes              out, told;
    bool               busy = false, asking = false, still = false, start = true, over = false;
    ps                 next = MS, half = 12500, most = 0, began = 0;
    int                answer = 0;
    long               heard = 0, windows = 0, filmed = 0, bytes = 0;
    size_t             known = 0, said = 0;  // said: when it was asked
    Wire               wire;
    Esp(Vboard& board, FILE* f) : b(board), film(f) {}
    void send(const Bytes& bytes_) {
        out = bytes_, bit = 0, busy = true, half = asking ? 37500 : dice(2) ? 18750 : 12500;  // 13.3, 26.7 or 40 MHz
        b.spi_cs_n = 0, b.spi_mosi = out[0] >> 7, said = wire.said.size(), told.clear(), bytes += (long)out.size();
        next = now + 100000 + dice(40000);
    }
    void check() {
        size_t to = said + 1;
        while (to > 0 && (to & 255) != told[1]) to--;
        if (to < known || to + 1 < said) wrong("how many bytes it heard", told[1], (long)wire.said.size());
        else {
            for (size_t i = 0; i < HEARD; i++)
                if (told[2 + i] != (to + i < 16 ? 0 : wire.said[to + i - 16])) wrong("a byte from the wire", (long)i, told[2 + i]);
            heard += (long)(to - known), known = to;
        }
        uint8_t window[WINDOW * WINDOW / 2];
        model_window(&model, window);
        for (int i = 0; i < WINDOW * WINDOW / 2; i++)
            if (told[2 + HEARD + (size_t)i] != window[i]) return wrong("the window: row and byte, and what it says", i / 32 * 1000 + i % 32, told[2 + HEARD + (size_t)i] << 8 | window[i]);
        windows++;
    }
    void step(bool resting) {  // called when now == next. resting: no picture is on its way
        if (busy) {
            if (bit == out.size() * 16) {
                b.spi_cs_n = 1, busy = false, next = now + US + dice(99999);
                if (told[0] != FPGA_ID) wrong("its id", told[0]);
                if (asking) asking = false, check();
                return;
            }
            if (bit & 1) b.spi_clk = 0;
            else {
                answer = (answer << 1 | b.miso) & 255;
                if (bit % 16 == 14) told.push_back((uint8_t)answer);
                b.spi_clk = 1;
            }
            b.eval();
            bit++;
            if (!(bit & 1) && bit < out.size() * 16) b.spi_mosi = out[bit / 16] >> (7 - bit / 2 % 8) & 1;
            next = now + half;
            return;
        }
        next = now + 5 * US;
        if (at < queue.size()) {
            send(queue[at++]);
            if (at == queue.size() && most < now - began) most = now - began;
            return;
        }
        if (start) {
            if (!b.irq_n && !b.lcd_mode) return (void)(b.lcd_mode = 1, start = false);
            if (!b.irq_n) wrong("hungry before it knows us");
            queue.clear(), at = 0, all_of_it(queue), start = false;
            b.lcd_mode = 0;
            return;
        }
        if (!b.lcd_mode) return (void)(b.lcd_mode = 1);
        if (b.irq_n || !resting) return;
        // a picture is complete
        queue.clear(), at = 0, began = now;
        if (!still) {  // the film's was shown: now the same without any step
            still = true;
            Bytes r = {TO_REGISTERS};
            r.insert(r.end(), model.reg, model.reg + REGISTERS), r[1 + R_PASSES] = 0;
            asking = true, send(Bytes(ANSWER, 0)), queue.push_back(r);
        } else {
            still = false;
            if (!next_picture(film, queue)) over = true;
            for (auto& t : queue) model_get(&model, t.data(), t.size());
            filmed++;
        }
    }
};

int main(int argc, char** argv) {
    Verilated::commandArgs(argc, argv);
    if (argc < 4) return 2;
    FILE*                       film = fopen(argv[1], "rb");
    const long                  skip = atol(argv[2]), want = atol(argv[3]);
    std::map<long, std::string> ppm;
    for (int i = 4; i + 2 < argc; i++)
        if (!strcmp(argv[i], "--ppm")) ppm[atol(argv[i + 1])] = argv[i + 2], i += 2;
    if (!film) return 2;
    model_init(&model);
    for (long i = 0; i <= skip; i++) {
        std::vector<Bytes> q;
        if (!next_picture(film, q)) return 2;
        for (auto& t : q) model_get(&model, t.data(), t.size());
        if (i < skip) model_move(&model);
    }
    const uint8_t passes = model.reg[R_PASSES];
    model.passes = 0, model.luck = 1;  // as the FPGA begins
    static Vboard b;
    static Panel  panel;
    static Esp    esp(b, film);
    b.spi_cs_n = 0, b.pmod = 255, b.eval();
    b.spi_cs_n = 1, b.eval();
    long good = 0, moved = 0;
    ps   clock = CLOCK, light[3] = {0, 0, 0}, dark = 0;
    bool resting = true;
    (void)passes;
    while (good < want && !esp.over && errors < 20 && now < 600000 * MS) {
        now = clock < esp.next ? clock : esp.next;
        if (esp.wire.next < now) now = esp.wire.next;
        if (now == esp.wire.next) esp.wire.step(b), b.eval();
        if (now == esp.next) esp.step(resting), b.eval();
        if (now != clock) continue;
        clock += CLOCK;
        b.lcd_fmark = panel.fmark();
        b.clk ^= 1;
        b.eval();
        for (int i = 0; i < 3; i++) light[i] += b.led >> i & 1;
        dark++;
        const int was = panel.command;
        if (!panel.look(b)) {
            if (panel.command == 0x2c && was != 0x2c) resting = false;
            continue;
        }
        resting = true;
        // Without steps all pixels must be right. With steps the memory is, after the picture
        if (!esp.still) {
            model_move(&model), moved++;
            continue;
        }
        long bad = 0;
        for (int y = 0; y < 240; y++)
            for (int x = 0; x < 320; x++) {
                const bool is = panel.seen[y][x] == model_pixel(&model, x, y);
                if (!is && !bad) printf("first at %d, %d: %04x, not %04x\n", x, y, panel.seen[y][x], model_pixel(&model, x, y));
                bad += !is;
            }
        if (bad) wrong("pixels are not the model's, in picture", bad, panel.pictures);
        else good++;
        if (ppm.count(good)) {
            FILE* f = fopen(ppm[good].c_str(), "wb");
            fprintf(f, "P6 320 240 255\n");
            for (int y = 0; y < 240; y++)
                for (int x = 0; x < 320; x++) {
                    const int p = panel.seen[y][x];
                    fputc((p >> 11) * 255 / 31, f), fputc((p >> 5 & 63) * 255 / 63, f), fputc((p & 31) * 255 / 31, f);
                }
            fclose(f);
        }
    }
    if (good < want && !esp.over) wrong("too few pictures", panel.pictures);
    if (!panel.on) wrong("the display is not on");
    if (panel.min_cycle < 66000 || panel.min_low < 15000 || panel.min_high < 15000 || panel.min_setup < 10000) wrong("the bus is too fast");
    if (panel.min_ahead < 0) wrong("the panel shows columns before they are there");
    printf("%ld pictures in which grains moved, then %ld pictures and %ld windows equal to the model; %d errors\n", moved, good, esp.windows, errors);
    printf("simulated %.2f s; a picture takes %.2f ms of %.2f; at most %.2f ms to send one\n", now / 1e12, panel.took / 1e9, Panel::REFRESH / 1e9, esp.most / 1e9);
    printf("the wire: %ld bytes heard; %ld times noise. The light: %.0f, %.0f, %.0f of 255\n", esp.heard, esp.wire.noise, 255. * light[0] / dark, 255. * light[1] / dark, 255. * light[2] / dark);
    printf("bus: cycle %.1f ns, low %.1f, high %.1f, setup %.1f; at least %.0f us ahead of the panel\n", panel.min_cycle / 1e3, panel.min_low / 1e3, panel.min_high / 1e3, panel.min_setup / 1e3,
           panel.min_ahead / 1e6);
    return errors != 0;
}
