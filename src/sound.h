// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The synthesizer, its ten tracks, the effects and the light.

#pragma once

#include <stdbool.h>
#include <stdint.h>

enum { SOUND_KEY, SOUND_ENTER, SOUND_ERROR, SOUND_DIG, SOUND_LAND, SOUND_SNAKE, SOUND_BITE, SOUND_FOUND, SOUND_BURP, SOUND_SLAM, SOUND_DROP, SOUNDS };

void     sound_reset(void);                               // silence: the tracks, the song and all settings gone
void     sound_event(int sound);                          // from either thread; no lock needed
unsigned sound_asked(int sound);                          // how often, since the start
void     sound_mix(int16_t* stereo, int frames, int rate);  // main thread, no lock held
void     sound_found(uint32_t rgb);                       // SOUND_FOUND, soft; the light in that colour
void     sound_dark(int eyes);                            // 1: at once no music, only effects and the room, and no light; 2: two lights look; 0: all is back
void     sound_swap(bool is);                             // left is right
uint32_t sound_led(int led);                              // 0xRRGGBB for the badge's six, 0 to 5

// For pictures that move with the music; no lock needed, from either thread
enum { T_KICK, T_SNARE, T_CLAP, T_HAT, T_DROP, T_BASS, T_ARP, T_LEAD, T_LEAD2, T_BELL, T_PAD, TRACKS };
int sound_beat(void);       // where in the beat, 0 to 255; -1: no music
int sound_step(void);       // which of the bar's 16 steps; -1: no music
int sound_bar(void);        // counts up from 0; -1: no music
int sound_glow(int track);  // 0 to 255: this track sounded just now

// What a track plays. A cell lasts `every` steps; a pattern starts again when
// it ends, and with the first bar after that
#define CELLS 128
typedef struct {
    uint8_t len, every;
    uint8_t note[CELLS][4];  // 0: nothing; HOLD; a drum: 1 soft, 2, 3 loud; else MIDI notes
} pattern_t;
#define HOLD 255

// For who shows it: on the main thread, where the music is made
const char*      sound_name(int track);
const pattern_t* sound_pattern(int track, int* step, bool* mine);  // step: where it is now; mine: no song, but beat.play(). NULL: the track is empty
float            sound_bpm(void);    // with plat_lock(): what was asked last
int              sound_level(void);  // the same for the song, 0 to 3

int         sound_track(const char* name);  // -1: there is none
const char* sound_parse(int track, const char* text, int every, pattern_t* to);  // NULL, or the place that is wrong; then len > CELLS: too many

// With plat_lock(); all of it starts with the next bar
void sound_play(int track, const pattern_t* p);
void sound_stop(int track);  // -1: all, the song too
void sound_song(int level);  // 0 to 3
void sound_tempo(float bpm);
void sound_swing(int percent);   // how late each second step is
void sound_filter(int percent);  // -1: it moves by itself
bool sound_song_now(int* level, int* filter);  // main thread: what these two were; false: Python's own loops play
