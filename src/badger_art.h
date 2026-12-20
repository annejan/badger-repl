// SPDX-FileCopyrightText: Stichting Badge.Team (the mascots), Anne Jan Brouwer (these pixels)
// SPDX-License-Identifier: CC-BY-4.0
//
// badge.team's badger, drawn by hand after their logo. He is put together from
// parts and looks to the right. Only badger.c includes this. There is no outline
// here: place() draws one around each part, also over the parts below it.
//   f fur  s its shade  o a line  l his glasses, 1 2 3 the light on them, in turn
//   u dark  p pink  w white  t v the television  0 its screen  h i his hat
//   . nothing  , nothing, and no outline either: here he goes on

#pragma once

typedef struct {
    int                n;
    const char* const* row;
    int                seat_x, seat_y;  // for a head: here she can sit, on this pixel
} Part;
#define HEAD(name, x, y, ...)                               \
    static const char* const name##_rows[] = {__VA_ARGS__}; \
    static const Part name = {(int)(sizeof(name##_rows) / sizeof(name##_rows[0])), name##_rows, x, y}
#define PART(name, ...) HEAD(name, 0, 0, __VA_ARGS__)

// ---- From the side
PART(body,
     ".....fffffffff......",
     "...fffffffffffffff..",
     "..ffffffffffffffffff",
     ".fffffffffffffffffff",
     "ffffffffffffffffffff",
     "ffffffofffffffffffff",
     "fsfffofffffffffosfff",
     "ssffffffffffffosffff",
     "sssfffsssffffssffffs",
     ".sssssssssssssssssss",
     "..ssssssssssssssss..");
PART(tail,
     "..f........",
     ".ff........",
     ".fff.......",
     "ffff.......",
     "fffff......",
     "ffoffff....",
     "fffoffff,,,",
     "sffffffff,,",
     ".ssffffff,,",
     "..sssfff,,,",
     "....sss,,,,");
PART(tail_up,
     "....f......",
     "...ff......",
     "...fff.....",
     "..ffff.....",
     "..fffff....",
     "..foffff...",
     "..ffofff,,,",
     "..sffffff,,",
     "..ssfffff,,",
     "...sssff,,,",
     ".....ss,,,,");
PART(tail_low,
     "ff.........",
     "ffff.......",
     "fffffff....",
     "sfffoffff,,",
     ".sfffofff,,",
     "..sssffff,,",
     "....ssss,,,");
PART(tail_brush,  // straight out, as he digs a shaft
     ".ffff......",
     "ffffffff...",
     "sffoffffff,",
     ".fffoffff,,",
     ".sffffofff,",
     "..ssfffff,,",
     "....ssss,,,");
HEAD(head, 6, 2,
     ".f........f.........",
     ".ff......fff........",
     ".fff.....ffff.......",
     ".fffff..fffff.......",
     "..fsfffffffff.......",
     "..ffffffffffff......",
     ".ffffffffffffff.....",
     ".flllllffllllff.....",
     "ool11llool1llfff....",
     "ffl12llffl2llfffll..",
     "sffllllffflllffffll.",
     ",sfflllfffllllfffff.",
     ",,sfffffffffffffoff.",
     ",,,sfffffffffoooff..",
     ",,,,ssssssssssss....");
HEAD(head_up, 4, 3,  // sniffs the air
     "................ll..",
     "......f.......fflll.",
     ".....fff....ffffflo.",
     ".ff..fffffffffffffo.",
     ".fffffffffffffffo...",
     ".fffffffflllfoof....",
     "..fsffffl1llffff....",
     "..fffffoll2lfff.....",
     "..fflllfflllff......",
     ".oolll1lfffff.......",
     ".fffl12lffff........",
     "sfffllllffff........",
     ",sffflfffff.........",
     ",,sffffffff.........",
     ",,,ssssssss.........");
HEAD(head_rest, 5, 3,  // as in the logo: a bit to you
     "........f.........",
     ".f......fff.......",
     ".fff....ffff......",
     ".fffff.fffff......",
     ".fsffffffffff.....",
     "..ffffffffffff....",
     "..fffffffffffff...",
     "..offffffffffff...",
     ".ffooflllllffllll.",
     ".ffffoll11looll1l.",
     "sffffol112lffl12l.",
     ".sffffllllffflllf.",
     "ssffffflllffffllf.",
     ",sffffffffffffff..",
     ",,sfffffffffouuf..",
     ",,,ssffffffffoof..",
     ",,,,,sssssfffff...");
HEAD(head_happy, 6, 2,
     ".f........f.........",
     ".ff......fff........",
     ".fff.....ffff.......",
     ".fffff..fffff.......",
     "..fsfffffffff.......",
     "..ffffffffffff......",
     ".ffffffffffffff.....",
     ".flllllffllllff.....",
     "ool11llool1llfff....",
     "ffl12llffl2llfffll..",
     "sffllllffflllffffll.",
     ",sfflllfffllllfffff.",
     ",,sfffffffffffffff..",
     ",,,sffffouuuuuu.....",
     ",,,,sffffpppps......",
     ",,,,,sssssss........");
HEAD(head_front, 8, 1,  // looks at you
     ".f.............f.",
     ".ff...........ff.",
     ".ffff.......ffff.",
     ".fsfffffffffffsf.",
     ".fffffffffffffff.",
     "..fffffffffffff..",
     ".fffffffffffffff.",
     "fflllllffflllllff",
     "ool11lloool11lloo",
     "ffl12llfffl12llff",
     ".ffllllfffllllff.",
     "..sfllfffffllfs..",
     "...sfffffffffs...",
     "....sfflllffs....",
     "....sfflllffs....",
     ".....sfffffs.....",
     ".....sfooofs.....",
     "......sssss......");
HEAD(head_front_happy, 8, 1,
     ".f.............f.",
     ".ff...........ff.",
     ".ffff.......ffff.",
     ".fsfffffffffffsf.",
     ".fffffffffffffff.",
     "..fffffffffffff..",
     ".fffffffffffffff.",
     "fflllllffflllllff",
     "ool11lloool11lloo",
     "ffl12llfffl12llff",
     ".ffllllfffllllff.",
     "..sfllfffffllfs..",
     "...sfffffffffs...",
     "....sfflllffs....",
     "....sfflllffs....",
     "....sfouuuofs....",
     ".....sopppos.....",
     ".....ssoooss.....",
     "......sssss......");

// Legs: the first rows are behind the edge of his body
PART(leg0, ",,,,,,,,.", ",ffff,,,.", "..ffff...", "...ffff..", "....fff..", "....ffff.", ".....fff.");
PART(leg1, ",,,,,,,,.", ",ffff,,,.", ".ffff....", ".ffff....", ".fff.....", ".ffff....", ".fffff...");
PART(leg2, ",,,,,,,,.", ",ffff,,,.", "ffff.....", "fff......", "fff......", "ffff.....", "ffff.....");
PART(leg3, ",,,,,,,,.", ",ffff,,,.", "ffff.....", "fff......", "ffff.....", ".fff.....");
PART(leg4, ",,,,,,,,.", ",ffff,,,.", ".ffff....", ".ffff....", "..ffff...");
PART(leg5, ",,,,,,,,.", ",ffff,,,.", "..ffff...", "...ffff..", "....ffff.", ".....fff.");
static const Part* const leg[6] = {&leg0, &leg1, &leg2, &leg3, &leg4, &leg5};
// The big arm that digs: forward, down, back
PART(arm0,
     ",,ff,..........",
     ",fffffff.......",
     ",fffffffff.....",
     ",,fffffffffff..",
     "....ffffffffffw",
     ".......fffffffw",
     "..........fffw.");
PART(arm1,
     ",,fff,......",
     ",fffff......",
     ",ffffff.....",
     "..fffffff...",
     "....ffffff..",
     "....ffffffw.",
     "....w.ww....");
PART(arm2,
     ",,fff,......",
     ",fffff......",
     ",fffff......",
     ".ffff.......",
     "fffff.......",
     "fffff.......",
     "w.ww........");
static const Part* const arm[3] = {&arm0, &arm1, &arm2};

// ---- He sits, leans back, and one leg is up
PART(sit_tail,
     "...f.......",
     "..ff.......",
     "..ff.......",
     ".fff.......",
     ".ffff......",
     "ffffff.....",
     "foffff.....",
     "fofffff....",
     "ffofffff...",
     "fffffffff,,",
     "sffffffff,,",
     "ssfffffff,,",
     ".sssfffff,,",
     "...ssssss,,");
PART(home,  // his home computer, on his shoulder like a boombox
     "...tt..........",
     "..tttt.........",
     ".tttvtt........",
     "tttvtvtt.......",
     ".ttvvtvtt......",
     ".tttvvtvtt.....",
     "..ttvtvvttt....",
     "...ttvvtvttt...",
     "...tttvtvvtttt.",
     "....tttvvtvtttt",
     ".....tttvtttttt",
     ".....tttttttvtt",
     "......tttttvtt.",
     ".......tttttt..");
PART(hold,  // the paw that holds it
     ".ffff.",
     "ffofff",
     "fofoff",
     "ffffff",
     ".fffff",
     ".fffff",
     "ffffff",
     "ffffff",
     "fffff.");
PART(sit_body,
     ".....fffffff............",
     "....fffffffff...........",
     "...ffffffffffff.........",
     "..ffffffffffffff........",
     "..ffffffffffffff........",
     ".fffffffffofffff........",
     ".ffffffffoffofff........",
     ".fffffffffffofffff......",
     "fffffffffffffffffff.....",
     "fffffffffffffffffff.....",
     "ffffffffffffffffffff....",
     "ffffffffffffffffffff....",
     "fffffffffffffffffffff...",
     "ffffffffffffffffffffff..",
     "ffffffffffffffffffffff..",
     "ffffffffffffffffffffff..",
     "sffffffffffffffffffffs..",
     "sfffffffffffffffffsss...",
     "sssfffffffffffffffss....",
     ".ssssssffffffssssss.....",
     "...ssssssssssssss.......");
PART(sit_leg,  // over the other, the foot up
     "...........ff..",
     "..........ffff.",
     ".........ffofff",
     ".........fffoff",
     "........ffffff.",
     ".......fffff...",
     ",,,,,fffffff...",
     ",,ffffffff.....",
     ",ffffffff......",
     ",fffffff.......",
     ",,fffff,.......");
PART(sit_far,
     ",,,,............",
     ",ssssss.......ss",
     ",sssssssss..ssss",
     ",,ssssssssssssss",
     ",,,,sssssssssss.");
PART(sit_arm,  // over the television
     "...........ffffff",
     ".........ffffffff",
     ".......ffffffffff",
     "......fffffffffff",
     ".....ffffffffffo.",
     "....fffffffffffo.",
     "...fffffffffffo..",
     "..fffffffffffo...",
     ".fffffffffffoffff",
     ".fffffffffffffffo",
     ".ffffffffffffffof",
     ".sffffffffffffoff",
     "..ssssssssssfofof",
     "...........fofof.");
PART(sit_hand,  // without one: on the ground
     ",,,,,ffff,",
     ",,,,ffffff",
     ",,,fffffff",
     ",,ffffffff",
     ",,ffffffff",
     ",,fffffff,",
     ",fffffff,,",
     ",fffffo,,,",
     ".ffffo,,,,",
     ".ffffo,,,,",
     ".ffffo,,,,",
     ".ffff.,,,,",
     ".ffff.,,,,",
     ".ffff.,,,,",
     ".fffff....",
     "ffffffff..",
     "ffofofff..");
PART(wipe,  // the arm at his brow, or behind his ear
     "..ffff.......",
     ".ffoffff.....",
     "ffofffffff...",
     ".fffff.ffff..",
     "........ffff.",
     ".........ffff",
     ".........ffff",
     "........ffff.",
     ".......ffff..",
     ".....ffffff..",
     ",,ffffffff...",
     ",,ffffff.....",
     ",,fffff......");
PART(tv,  // 10 by 7 of it is the screen
     "tttttttttttttt",
     "tvvvvvvvvvvvvt",
     "tv0000000000vt",
     "tv0000000000vt",
     "tv0000000000vt",
     "tv0000000000vt",
     "tv0000000000vt",
     "tv0000000000vt",
     "tv0000000000vt",
     "tvvvvvvvvvvvvt",
     "ttttttttttotot",
     ".vvvvvvvvvvvv.");

// ---- Asleep, his chin on the ground and the tail around him
PART(lie_body,
     ".......fffffffff........",
     "....ffffffffffffffff....",
     "..fffffffffffffffffff...",
     ".fffffffffffffffffffff..",
     ".ffffffffffffffffffffff.",
     "fffffffffffoffffffffffff",
     "ffffffffffofffffffffffff",
     "ffffffffffffffffffffffff",
     "ssffffffffffffffffffffff",
     "sssfffffffffffffffffffff",
     ".sssssssssssssssssssssss",
     "...sssssssssssssssssss..");
PART(lie_tail,
     "..ffff...............",
     ".ffffffffff..........",
     "ffffffffffffffff.....",
     "ffffofffffffffffffff.",
     "sffffffoffffffffffff.",
     ".sssfffffffffffff....",
     "...sssssssss.........");
PART(lie_paw,
     ",,,ffffff.",
     ",,fffffoff",
     ",,ssssssso");

// ---- The hat, for his adventures: the brim lies on his head, his ears come through
PART(hat,
     "......hhhhhh....",
     "....hhhhhhhhh...",
     "....hhhhhhhhh...",
     "....lllllllll...",
     "hh.hhhhhhhhhhhhh",
     ".hhhhhhhhhhhhh..");
