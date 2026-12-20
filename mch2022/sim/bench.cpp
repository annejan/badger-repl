// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
// Plays the rest of the badge for the FPGA: the ESP32 that sends by SPI, and the
// ILI9341 that gets the pictures. Every picture must be the model's, bit for bit.
//   bench PICTURES [--raw out.raw] [--ppm NUMBER out.ppm]...
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include "Vboard.h"
#include "verilated.h"
extern "C" {
#include "../model/pixel.h"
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
    uint16_t seen[KITE_H][KITE_W];  // [column][page]: on the badge those are y and x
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
            if (command == 0x2c && n && n != KITE_W * KITE_H * 2) wrong("a picture of so many bytes", n);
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
            if (page >= KITE_W) return wrong("too many bytes"), false;
            seen[column][page] = (uint16_t)(high << 8 | byte);
            if (++column < KITE_H) return false;
            const ps ahead = (4 + page) * LINE - phase();  // until the panel shows this page
            if (ahead < min_ahead) min_ahead = ahead;
            column = 0;
            if (++page < KITE_W) return false;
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
            b.pmod = 255, pin = (int)dice(8);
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
struct Esp {
    Vboard& b;
    Bytes   out;
    size_t  bit = 0;
    bool    busy = false;
    ps      next = MS, half = 18750, ended = 0;
    int     stage = 0, answer = 0;
    kite_t  kite = {};
    Bytes   packet, shown, before;  // shown: the last whole packet that was sent
    long    sent = 0, asked = 0, heard = 0;
    bool    asking = false;
    Wire    wire;
    uint8_t told[20] = {};
    size_t  known = 0;
    // What it told must be what was said, up to a byte that has just come
    void check_told() {
        size_t to = wire.said.size() + 1;
        while (to > 0 && (to & 255) != told[1]) to--;
        if (told[0] != KITE_ID || to > wire.said.size() || to < known || wire.said.size() - to > 1 ) return wrong("how many bytes it heard", told[1], (long)wire.said.size());
        for (size_t i = 0; i < 16; i++)
            if (told[2 + i] != (to + i < 16 ? 0 : wire.said[to + i - 16])) wrong("a byte from the wire", (long)i, told[2 + i]);
        const long more = (long)(to - known);
        heard += more > 16 ? 16 : more, known = to, asked++;  // here it asks too seldom to get all
    }
    ps      spent = 0;
    Esp(Vboard& board) : b(board) {}
    void send(const Bytes& bytes) {
        out = bytes, bit = 0, busy = true, half = asking ? 100000 : dice(2) ? 18750 : 12500;  // 5, 26.7 or 40 MHz
        b.spi_cs_n = 0, b.spi_mosi = out[0] >> 7;
        next = now + 100000 + dice(40000), spent = now;
    }
    void step(long pictures) {  // called when now == next
        if (busy) {
            if (bit == out.size() * 16) {
                b.spi_cs_n = 1, busy = false, next = now + 2 * US + dice(99999), spent = now - spent;
                if (asking) asking = false, check_told();
                if (out.size() == KITE_PACKET + 1 && out[0] == KITE_COMMAND) before = shown, shown = packet, ended = now, sent++;
                return;
            }
            if (bit & 1) {
                b.spi_clk = 0;
            } else {
                answer = (answer << 1 | b.miso) & 255;
                if (bit == 14 && answer != KITE_ID) wrong("the answer", answer);
                if (asking && bit % 16 == 14) told[bit / 16] = (uint8_t)answer;
                b.spi_clk = 1;
            }
            b.eval();
            bit++;
            if (!(bit & 1) && bit < out.size() * 16) b.spi_mosi = out[bit / 16] >> (7 - bit / 2 % 8) & 1;
            next = now + half;
            return;
        }
        next = now + 5 * US;
        if (stage < 2 && !b.irq_n) wrong("an interrupt that the old launcher would not understand");
        if (stage == 0) {
            if (!b.cs_n || !b.rst_n || !b.irq_n || !b.wr_n) wrong("a pin is driven before the screen is ours");
            b.lcd_mode = 1, stage++;
        } else if (stage <= 8) {  // the tables, in parts of 4 KB
            const int at = (stage - 1) * 4096;
            Bytes     t = {KITE_TABLE, (uint8_t)(at >> 8), 0};
            t.insert(t.end(), &tables[0][0][0] + at, &tables[0][0][0] + at + 4096);
            send(t), stage++;
        } else if (stage == 9) {
            if (b.irq_n) wrong("it does not ask for a packet");  // the old launcher tells every FPGA program the buttons: not for us
            send({0xf4, 0, 0, 0, 1}), stage++;
        } else if (pictures < 2) {  // first the test card
        } else if (stage == 10) {  // a packet that stops half way
            packet.assign(KITE_PACKET, 0x55);
            Bytes t = {KITE_COMMAND};
            t.insert(t.end(), packet.begin(), packet.begin() + 700);
            send(t), stage++;
        } else if (stage > 10 && dice(600) == 0) {
            asking = true, send(Bytes(20, 0));
        } else if (!b.irq_n) {
            if (stage == 11 && sent > 60 && dice(400)) return;  // later on: too late sometimes, and while a picture begins
            packet.resize(KITE_PACKET);
            kite.beat = sent / 60. * 124 / 60;
            if (dice(40) == 0) kite.gust = 1;
            kite_picture(&kite, sent / 60., 1 / 60., packet.data());
            Bytes t = {KITE_COMMAND};
            t.insert(t.end(), packet.begin(), packet.end());
            send(t);
        }
    }
};

int main(int argc, char** argv) {
    Verilated::commandArgs(argc, argv);
    const long                 want = argc > 1 ? atol(argv[1]) : 100;
    FILE*                      raw  = nullptr;
    std::map<long, std::string> ppm;
    for (int i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "--raw") && i + 1 < argc) raw = fopen(argv[++i], "wb");
        if (!strcmp(argv[i], "--ppm") && i + 2 < argc) ppm[atol(argv[i + 1])] = argv[i + 2], i += 2;
    }
    make_tables();
    static Vboard b;
    static Panel  panel;
    static Esp    esp(b);
    b.spi_cs_n = 1, b.pmod = 255;
    b.eval();
    Bytes expected, other;
    long  good = 0, cards = 0, different = 0;
    ps    clock = CLOCK;
    while (panel.pictures < want + 2 && errors < 20 && now < 60000 * MS) {
        now = clock < esp.next ? clock : esp.next;
        if (esp.wire.next < now) now = esp.wire.next;
        if (now == esp.wire.next) esp.wire.step(b), b.eval();
        if (now == esp.next) esp.step(panel.pictures), b.eval();
        if (now != clock) continue;
        clock += CLOCK;
        b.lcd_fmark = panel.fmark();
        b.clk ^= 1;
        b.eval();
        const int was = panel.command;
        if (!panel.look(b)) {
            if (panel.command == 0x2a && was != 0x2a) {  // the FPGA has just taken its packet
                if (expected != esp.shown) different++;
                expected = esp.shown, other = now - esp.ended < US ? esp.before : esp.shown;
            }
            continue;
        }
        const long n = panel.pictures;
        long       bad = 0, bad_other = 0;
        for (int y = 0; y < KITE_H; y++)
            for (int x = 0; x < KITE_W; x++) {
                const uint16_t p = panel.seen[y][x];
                bad += p != (expected.empty() ? test_card(x, y) : pixel(expected.data(), x, y));
                if (bad && !other.empty()) bad_other += p != pixel(other.data(), x, y);
            }
        if (bad && (other == expected || bad_other)) wrong("pixels are not the model's, in picture", bad, n);
        else (expected.empty() ? cards : good)++;
        if (raw && !expected.empty()) fwrite(panel.seen, sizeof(panel.seen), 1, raw);
        if (ppm.count(n)) {
            FILE* f = fopen(ppm[n].c_str(), "wb");
            fprintf(f, "P6 %d %d 255\n", KITE_W, KITE_H);
            for (int y = 0; y < KITE_H; y++)
                for (int x = 0; x < KITE_W; x++) {
                    const int p = panel.seen[y][x];
                    fputc((p >> 11) * 255 / 31, f), fputc((p >> 5 & 63) * 255 / 63, f), fputc((p & 31) * 255 / 31, f);
                }
            fclose(f);
        }
    }
    if (raw) fclose(raw);
    if (panel.pictures < want + 2) wrong("too few pictures", panel.pictures);
    if (!panel.on) wrong("the display is not on");
    if (panel.min_cycle < 66000 || panel.min_low < 15000 || panel.min_high < 15000 || panel.min_setup < 10000) wrong("the bus is too fast");
    if (panel.min_ahead < 0) wrong("the panel shows columns before they are there");
    printf("%ld test cards and %ld pictures equal to the model, of %ld different packets; %d errors\n", cards, good, different, errors);
    printf("simulated %.2f s; a picture takes %.2f ms of %.2f; a packet %.2f ms\n", now / 1e12, panel.took / 1e9, Panel::REFRESH / 1e9, esp.spent / 1e9);
    printf("the wire: %ld bytes heard, asked %ld times; %ld times noise\n", esp.heard, esp.asked, esp.wire.noise);
    if (esp.heard < want * 10) wrong("too little heard", esp.heard);
    printf("bus: cycle %.1f ns, low %.1f, high %.1f, setup %.1f; at least %.0f us ahead of the panel\n", panel.min_cycle / 1e3, panel.min_low / 1e3,
           panel.min_high / 1e3, panel.min_setup / 1e3, panel.min_ahead / 1e6);
    return errors != 0;
}
