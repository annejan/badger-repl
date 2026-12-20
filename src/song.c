// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The badger's tune: 64 bars, in three layers. It is written in the same
// patterns that one types after >>> import beat.
//
// The hook is the prompt itself: >>> is three short notes, then the long one.
// In the middle part the bass walks down the scale, one step a bar: he digs.

#include "song.h"

// The harmony: a chord a bar
#define CH_A  "em c g d/f# c g/b am7 d"
#define CH_A4 "em c g d/f# c g/b am7 b7"
#define CH_B  "g d/f# em bm/d c g/b am7 d"
#define CH_B2 "g d/f# em bm/d c g/b am7 b7"
#define CH_C  "cmaj7 d bm7 em cmaj7 d g b7/d#"
#define CH_C2 "cmaj7 d bm7 em am7 g/b cmaj7 d"
#define CH_1  "em em cmaj7/e cmaj7/e am/e am/e b7/d# b7/d#"
#define CH_2  "em em g/d g/d cmaj7 cmaj7 am7 b7"

// The theme, in eighths
#define TH_1  "g5 - - f#5 e5 - b4 - | c5 - - - . e5 e5 e5 |"
#define TH_2  "b5 - - a5 g5 - d5 - | f#5 - - - . a5 a5 a5 |"
#define TH_3  "c6 - - b5 g5 - e5 - | d5 - g5 - b5 - a5 - |"
#define TH_4  "a5 - - g5 e5 - c5 - | d5 - e5 - f#5 b4 b4 b4"
#define TH_4B "a5 - - g5 a5 - b5 - | c6 - - b5 . a5 a5 a5"
#define TH_4C "a5 - - g5 a5 - b5 - | b5 - a5 - f#5 b4 b4 b4"
// and the voice under it
#define UN_1  "e5 - - d5 b4 - g4 - | g4 - - - . c5 c5 c5 |"
#define UN_2  "g5 - - f#5 d5 - b4 - | d5 - - - . f#5 f#5 f#5 |"
#define UN_3  "g5 - - g5 e5 - c5 - | b4 - d5 - g5 - f#5 - |"
#define UN_4  "e5 - - e5 c5 - a4 - | a4 - a4 - d5 f#4 f#4 f#4"
#define UN_4B "e5 - - e5 e5 - g5 - | a5 - - g5 . f#5 f#5 f#5"
#define UN_4C "e5 - - e5 e5 - g5 - | f#5 - f#5 - d#5 f#4 f#4 f#4"
// Digging: the same figure, each time one step lower; then up into the light
#define DG_1  "b5 - - - d6 - b5 - | a5 - - - . f#5 g5 a5 |"
#define DG_2  "g5 - - - b5 - g5 - | f#5 - - - . d5 e5 f#5 |"
#define DG_3  "e5 - - - g5 - e5 - | d5 - - - . b4 c5 d5 |"
#define DG_4  "c5 - e5 - g5 - a5 - | b5 - a5 - . a5 a5 a5"
#define DG_4B "c5 - e5 - a5 - c6 - | b5 - a5 - f#5 - d#5 -"

#define REST4 ". . . . . . . . | . . . . . . . . | . . . . . . . . | . . . . . . . . |"

// The bass, in steps: root, octave, and the note that leads on
#define BA(r, o, n) r "- ." r ". ." o "- . ." r "." r "." n "- "
#define BB(r, o, n) r "- - - . ." r "- " o "." r "- ." o n "- "
#define BL(r, n)    r "- - . . ." r "- . .  " r "- . . " n "- "
#define BASS_A  BA("e2", "e3", "d2") BA("c2", "c3", "e2") BA("g2", "g3", "g2") BA("f#2", "f#3", "d2") \
                BA("c2", "c3", "c2") BA("b1", "b2", "b1") BA("a1", "a2", "c2")
#define BASS_B  BB("g2", "g3", "g2") BB("f#2", "f#3", "f#2") BB("e2", "e3", "e2") BB("d2", "d3", "d2") \
                BB("c2", "c3", "c2") BB("b1", "b2", "b1") BB("a1", "a2", "c2")
#define BASS_L  BL("e2", "d2") BL("c2", "e2") BL("g2", "g2") BL("f#2", "d2") BL("c2", "c2") BL("b1", "b1") BL("a1", "c2")
#define BASS_LB BL("g2", "g2") BL("f#2", "f#2") BL("e2", "e2") BL("d2", "d2") BL("c2", "c2") BL("b1", "b1") BL("a1", "c2")

// The drums: one bar, and the bars that fill
#define X2(a)   a a
#define X3(a)   a a a
#define X7(a)   a a a a a a a
#define K4      "X...x...X...x..."
#define K4B     "X...x...X...x.x."
#define KB      "X...x..xX...x..."
#define KF      "X...x...X.x....."
#define CL      "....x.......x..."
#define SN      ".......o.o....o."
#define SNF     ".......o.oxx.xXX"
#define SNG     ".......o.oxx...."
#define HA      "x.o.x.o.x.o.x.ox"
#define HB      "xxoxxxoxxxoxxxox"
#define HC      "x.x.x.x.x.x.x.x."

#define KICK [T_KICK] = {X3(K4) K4B X3(K4) KF, 1}
#define KICKB [T_KICK] = {X3(KB) K4B X3(KB) KF, 1}
#define SNARE [T_SNARE] = {X7(SN) SNF, 1}

const section_t song[3][SECTIONS] = {
    // 1: under the ground, in the dark. It drips; somewhere a bell knows the tune
    {
        {{[T_PAD] = {CH_1, 16}, [T_DROP] = {"..x.......................o.....", 1}, [T_BASS] = {"e2 - - . . . . e2", 2}}, 12, 22, false, false},
        {{[T_PAD] = {CH_1, 16}, [T_DROP] = {"..........x..........o......x...", 1}, [T_BASS] = {"e2 - - . . . . e2", 2},
          [T_BELL] = {". . . . . b4 b4 b4 | g5 - - - - - - - | . . . . . . . . | . . . . . . . . "
                      ". . . . . e5 e5 e5 | b5 - - - - - - - | . . . . . . . . | . . . . . . . .", 2}}, 18, 30, false, false},
        {{[T_PAD] = {CH_2, 16}, [T_DROP] = {"..x...........o.......x.........", 1}, [T_BASS] = {"e2 e2 d2 d2 c2 c2 a1 b1", 16},
          [T_BELL] = {"g5 - - f#5 e5 - b4 - | . . . . . . . . | b5 - - a5 g5 - d5 - | . . . . . . . . |"
                      "c6 - - b5 g5 - e5 - | . . . . . . . . | a5 - - g5 e5 - c5 - | d#5 - - - - - - -", 2}}, 25, 40, false, false},
        {{[T_PAD] = {CH_2, 16}, [T_DROP] = {"..x.......x...o.......x.....o...", 1}, [T_BASS] = {"e2 e2 d2 d2 c2 c2 a1 b1", 16},
          [T_ARP] = {CH_2, 16},
          [T_BELL] = {"e5 - - - - - - - | . . . . . b4 b4 b4 | d5 - - - - - - - | . . . . . d5 d5 d5 |"
                      "g5 - - - - - - - | . . . . . e5 e5 e5 | a5 - - - - - - - | . . . . . b4 b4 b4", 2}}, 25, 12, false, false},
        {{[T_PAD] = {CH_1, 16}, [T_DROP] = {"......x...........o.........x...", 1}, [T_BASS] = {"e2 - - . . . . e2", 2},
          [T_BELL] = {"g5 - - - - - - - | f#5 - - - - - b5 - | g5 - - - - - - - | e5 - - - - - - - |"
                      "c6 - - - - - b5 - | a5 - - - - - - - | f#5 - - - - - a5 - | b5 - - - - - - -", 2}}, 12, 25, false, false},
        {{[T_PAD] = {CH_1, 16}, [T_DROP] = {"..x.......................o.x...", 1}, [T_BASS] = {"e2 - - . . . . e2", 2},
          [T_ARP] = {CH_1, 16}}, 25, 12, false, false},
        {{[T_PAD] = {CH_C, 16}, [T_DROP] = {"..........x..........o......x...", 1}, [T_BASS] = {"c2 d2 b1 e2 c2 d2 g1 d#2", 16},
          [T_BELL] = {". . e5 - g5 - b5 - | a5 - - - f#5 - - - | . . d5 - f#5 - a5 - | g5 - - - - - - - |"
                      ". . e5 - g5 - b5 - | d6 - - - a5 - - - | b5 - - - g5 - - - | a5 - - - f#5 - - -", 2}}, 30, 50, false, false},
        {{[T_PAD] = {CH_C2, 16}, [T_DROP] = {"..x.......x...o.......x.....o...", 1}, [T_BASS] = {"c2 d2 b1 e2 a1 b1 c2 d2", 16},
          [T_ARP] = {CH_C2, 16},
          [T_BELL] = {". . e5 - g5 - b5 - | a5 - - - . b4 b4 b4 | d5 - - - - - - - | . . . . . e5 e5 e5 |"
                      "g5 - - - - - - - | . . . . . g5 g5 g5 | b5 - - - - - - - | a5 - - - . b4 b4 b4", 2}}, 45, 20, false, false},
    },
    // 2: he goes. The beat, the chip, and the tune only where it breathes
    {
        {{[T_KICK] = {K4, 1}, [T_HAT] = {HC, 1}, [T_PAD] = {CH_A, 16}, [T_BASS] = {BASS_L BL("d2", "d#2"), 1}, [T_DROP] = {"..x...........o.......x.........", 1}}, 25, 45, true, false},
        {{KICK, [T_HAT] = {HA, 1}, [T_CLAP] = {CL, 1}, [T_PAD] = {CH_A, 16}, [T_BASS] = {BASS_L BL("d2", "g1"), 1}, [T_ARP] = {CH_A, 16},
          [T_BELL] = {"g5 - - - - - - - | . . . . . e5 e5 e5 | b5 - - - - - - - | . . . . . a5 a5 a5 |"
                      "c6 - - - - - - - | . . . . . . . . | a5 - - - - - - - | . . . . . a5 a5 a5", 2}}, 35, 55, false, false},
        {{KICKB, [T_HAT] = {HA, 1}, [T_CLAP] = {CL, 1}, [T_PAD] = {CH_B, 16}, [T_BASS] = {BASS_LB BL("d2", "g1"), 1}, [T_ARP] = {CH_B, 16},
          [T_BELL] = {"b5 - - - - - - - | a5 - - - - - - - | g5 - - - - - - - | f#5 - - - - - - - |"
                      "e5 - - - - - - - | d5 - - - - - - - | c5 - e5 - g5 - a5 - | b5 - - - a5 - - -", 2}}, 45, 60, true, false},
        {{KICKB, SNARE, [T_HAT] = {HB, 1}, [T_CLAP] = {CL, 1}, [T_PAD] = {CH_B2, 16}, [T_BASS] = {BASS_LB BL("b1", "b1"), 1}, [T_ARP] = {CH_B2, 16},
          [T_BELL] = {"b5 - - - d6 - b5 - | a5 - - - - - - - | g5 - - - b5 - g5 - | f#5 - - - - - - - |"
                      "e5 - - - g5 - e5 - | d5 - - - - - - - | c5 - e5 - a5 - c6 - | b5 - - - - - - -", 2}}, 50, 65, false, false},
        {{[T_HAT] = {HC, 1}, [T_DROP] = {"..x.......x...o.......x.....o...", 1}, [T_PAD] = {CH_C, 16}, [T_BASS] = {"c2 d2 b1 e2 c2 d2 g1 d#2", 16},
          [T_BELL] = {". . e5 - g5 - b5 - | a5 - - - - - f#5 - | . . d5 - f#5 - a5 - | g5 - - - - - - - |"
                      ". . e5 - g5 - b5 - | d6 - - - a5 - - - | b5 - - - - - - - | a5 - - - f#5 - - -", 2}}, 60, 25, true, false},
        {{[T_KICK] = {X2("................") X2(K4) X2(K4) X2(K4), 1}, [T_HAT] = {HA, 1}, [T_PAD] = {CH_C2, 16},
          [T_BASS] = {BL("c2", "c2") BL("d2", "d2") BL("b1", "d2") BL("e2", "b1") BL("a1", "a1") BL("b1", "b1") BL("c2", "c2") BL("d2", "d#2"), 1},
          [T_ARP] = {CH_C2, 16}}, 20, 65, false, true},
        {{KICK, SNARE, [T_HAT] = {HA, 1}, [T_CLAP] = {CL, 1}, [T_PAD] = {CH_A, 16}, [T_BASS] = {BASS_L BL("d2", "d#2"), 1}, [T_ARP] = {CH_A, 16},
          [T_BELL] = {TH_1 TH_2 TH_3 TH_4, 2}}, 55, 65, true, false},
        {{KICK, SNARE, [T_HAT] = {HB, 1}, [T_CLAP] = {CL, 1}, [T_PAD] = {CH_A4, 16}, [T_BASS] = {BASS_L BL("b1", "d#2"), 1}, [T_ARP] = {CH_A4, 16}}, 60, 30, false, false},
    },
    // 3: all of it
    {
        {{KICK, [T_HAT] = {HA, 1}, [T_CLAP] = {CL, 1}, [T_PAD] = {CH_A, 16}, [T_BASS] = {BASS_A BA("d2", "d3", "d#2"), 1}, [T_ARP] = {CH_A, 16},
          [T_LEAD] = {TH_1 TH_2 TH_3 TH_4, 2}}, 40, 55, true, false},
        {{KICK, SNARE, [T_HAT] = {HA, 1}, [T_CLAP] = {CL, 1}, [T_PAD] = {CH_A, 16}, [T_BASS] = {BASS_A BA("d2", "d3", "f#2"), 1}, [T_ARP] = {CH_A, 16},
          [T_LEAD] = {TH_1 TH_2 TH_3 TH_4B, 2}, [T_LEAD2] = {REST4 UN_3 UN_4B, 2}}, 50, 65, false, false},
        {{KICKB, SNARE, [T_HAT] = {HB, 1}, [T_CLAP] = {CL, 1}, [T_PAD] = {CH_B, 16}, [T_BASS] = {BASS_B BB("d2", "d3", "f#2"), 1}, [T_ARP] = {CH_B, 16},
          [T_LEAD] = {DG_1 DG_2 DG_3 DG_4, 2}}, 60, 70, true, false},
        {{KICKB, SNARE, [T_HAT] = {HB, 1}, [T_CLAP] = {CL, 1}, [T_PAD] = {CH_B2, 16}, [T_BASS] = {BASS_B BB("b1", "b2", "b1"), 1}, [T_ARP] = {CH_B2, 16},
          [T_LEAD] = {DG_1 DG_2 DG_3 DG_4B, 2},
          [T_BELL] = {"g5 - - - - - - - | . . . . . . . . | e5 - - - - - - - | . . . . . . . . |"
                      "c6 - - - - - - - | b5 - - - - - - - | a5 - - - - - - - | d#6 - - - b5 - - -", 2}}, 65, 80, false, false},
        {{[T_DROP] = {"..x.......x...o.......x.....o...", 1}, [T_PAD] = {CH_C, 16}, [T_BASS] = {"c2 d2 b1 e2 c2 d2 g1 d#2", 16},
          [T_BELL] = {". . e5 - g5 - b5 - | a5 - - - - - f#5 - | . . d5 - f#5 - a5 - | g5 - - - - - - - |"
                      ". . e5 - g5 - b5 - | d6 - - - a5 - - - | b5 - - - - - - - | a5 - - - f#5 - - -", 2}}, 70, 25, true, false},
        {{[T_KICK] = {X2("................") X2(K4) X2(K4) K4 "x.x.x.x.xxxx....", 1}, [T_HAT] = {HA, 1},
          [T_SNARE] = {X3(X2("................")) "o...o...o...o...o.o.o.o.xxXX....", 1}, [T_PAD] = {CH_C2, 16},
          [T_BASS] = {BL("c2", "c2") BL("d2", "d2") BL("b1", "d2") BL("e2", "b1") BL("a1", "a1") BL("b1", "b1") BL("c2", "c2") "d2 - - - - - - - - - - . . . . .", 1},
          [T_ARP] = {CH_C2, 16},
          [T_LEAD] = {". . . . . b4 b4 b4 | a4 - - - . . . . | . . . . . d5 d5 d5 | b4 - - - . . . . |"
                      ". . . . . e5 e5 e5 | g5 - - - . g5 g5 g5 | b5 - - - - - - - | a5 - - - . b4 b4 b4", 2}}, 20, 90, false, true},
        {{KICK, SNARE, [T_HAT] = {HB, 1}, [T_CLAP] = {CL, 1}, [T_PAD] = {CH_A, 16}, [T_BASS] = {BASS_A BA("d2", "d3", "d#2"), 1}, [T_ARP] = {CH_A, 16},
          [T_LEAD] = {TH_1 TH_2 TH_3 TH_4, 2}, [T_LEAD2] = {UN_1 UN_2 UN_3 UN_4, 2},
          [T_DROP] = {"...x..x.....x...", 1}}, 75, 85, true, false},
        {{KICK, SNARE, [T_HAT] = {HB, 1}, [T_CLAP] = {CL, 1}, [T_PAD] = {CH_A4, 16}, [T_BASS] = {BASS_A BA("b1", "b2", "d#2"), 1}, [T_ARP] = {CH_A4, 16},
          [T_LEAD] = {TH_1 TH_2 TH_3 TH_4C, 2}, [T_LEAD2] = {UN_1 UN_2 UN_3 UN_4C, 2}, [T_DROP] = {"...x..x.....x...", 1},
          [T_BELL] = {"g5 - - - - - - - | e5 - - - - - - - | d6 - - - - - - - | f#5 - - - - - - - |"
                      "e6 - - - - - - - | d6 - - - - - - - | c6 - - - - - - - | b5 - - - - - - -", 2}}, 85, 50, false, false},
    },
};
