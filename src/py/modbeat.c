// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// >>> import beat: music of one's own, a line at a time. All of it starts with
// the next bar, so it always fits

#include "plat.h"
#include "py/obj.h"
#include "py/runtime.h"
#include "repl.h"
#include "score.h"
#include "sound.h"

static int track_of(mp_obj_t name) {
    const int t = sound_track(mp_obj_str_get_str(name));
    if (t < 0) mp_raise_ValueError(MP_ERROR_TEXT("tracks: kick snare clap hat drop bass arp lead lead2 bell pad"));
    return t;
}
static int number(mp_obj_t o, int from, int to, const char* what) {
    const int n = mp_obj_get_int(o);
    if (n < from || n > to) mp_raise_msg_varg(&mp_type_ValueError, MP_ERROR_TEXT("%s: %d to %d"), what, from, to);
    return n;
}

static mp_obj_t beat_play(size_t n, const mp_obj_t* a) {  // play(track, pattern[, every])
    repl_guard("play");
    const int   t     = track_of(a[0]);
    const char* text  = mp_obj_str_get_str(a[1]);
    const int   every = n > 2 ? number(a[2], 1, 64, "every") : 1;
    pattern_t   p;
    const char* wrong = sound_parse(t, text, every, &p);
    if (wrong != NULL && p.len > CELLS) mp_raise_ValueError(MP_ERROR_TEXT("at most 128 cells"));
    if (wrong != NULL) mp_raise_msg_varg(&mp_type_ValueError, t <= T_DROP ? MP_ERROR_TEXT("x X o . but not '%.12s'") : MP_ERROR_TEXT("notes are c4 eb2 f#5 . - but not '%.12s'"), wrong);
    plat_lock();
    sound_play(t, &p);
    score_hand();
    plat_unlock();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(beat_play_obj, 2, 3, beat_play);

static mp_obj_t beat_stop(size_t n, const mp_obj_t* a) {  // stop(), stop('kick'), stop(['kick', 'hat'])
    repl_guard("stop");
    unsigned which = 0;
    if (n == 1 && !mp_obj_is_str(a[0])) {
        size_t    len;
        mp_obj_t* item;
        mp_obj_get_array(a[0], &len, &item);
        for (size_t i = 0; i < len; i++) which |= 1u << track_of(item[i]);
    } else if (n == 1) {
        which = 1u << track_of(a[0]);
    }
    plat_lock();
    if (n == 0) sound_stop(-1);
    for (int t = 0; t < TRACKS; t++)
        if (which >> t & 1) sound_stop(t);
    plat_unlock();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(beat_stop_obj, 0, 1, beat_stop);

static mp_obj_t beat_song(size_t n, const mp_obj_t* a) {
    repl_guard("song");
    const int level = n > 0 ? number(a[0], 0, 3, "song") : 3;
    plat_lock();
    sound_song(level);
    score_hand();
    plat_unlock();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(beat_song_obj, 0, 1, beat_song);

static mp_obj_t beat_tempo(mp_obj_t b) {
    repl_guard("tempo");
    const int bpm = number(b, 40, 240, "tempo");
    plat_lock();
    sound_tempo((float)bpm);
    plat_unlock();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(beat_tempo_obj, beat_tempo);

static mp_obj_t beat_swing(mp_obj_t s) {
    repl_guard("swing");
    const int percent = number(s, 0, 50, "swing");
    plat_lock();
    sound_swing(percent);
    plat_unlock();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(beat_swing_obj, beat_swing);

static mp_obj_t beat_filter(size_t n, const mp_obj_t* a) {  // filter(0 to 100); filter(): by itself
    repl_guard("filter");
    const int percent = n > 0 ? number(a[0], 0, 100, "filter") : -1;
    plat_lock();
    sound_filter(percent);
    plat_unlock();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(beat_filter_obj, 0, 1, beat_filter);

static mp_obj_t beat_show(size_t n, const mp_obj_t* a) {  // show(): the pattern, also of a song; show(False): never
    repl_guard("show");
    const bool is = n == 0 || mp_obj_is_true(a[0]);
    plat_lock();
    score_show(is);
    plat_unlock();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(beat_show_obj, 0, 1, beat_show);

static mp_obj_t beat_step(void) {
    repl_guard("step");
    return mp_obj_new_int(sound_step());
}
static MP_DEFINE_CONST_FUN_OBJ_0(beat_step_obj, beat_step);

static const mp_rom_map_elem_t beat_globals_table[] = {
    {MP_ROM_QSTR(MP_QSTR___name__), MP_ROM_QSTR(MP_QSTR_beat)},
    {MP_ROM_QSTR(MP_QSTR_play), MP_ROM_PTR(&beat_play_obj)},
    {MP_ROM_QSTR(MP_QSTR_stop), MP_ROM_PTR(&beat_stop_obj)},
    {MP_ROM_QSTR(MP_QSTR_song), MP_ROM_PTR(&beat_song_obj)},
    {MP_ROM_QSTR(MP_QSTR_tempo), MP_ROM_PTR(&beat_tempo_obj)},
    {MP_ROM_QSTR(MP_QSTR_swing), MP_ROM_PTR(&beat_swing_obj)},
    {MP_ROM_QSTR(MP_QSTR_filter), MP_ROM_PTR(&beat_filter_obj)},
    {MP_ROM_QSTR(MP_QSTR_show), MP_ROM_PTR(&beat_show_obj)},
    {MP_ROM_QSTR(MP_QSTR_step), MP_ROM_PTR(&beat_step_obj)},
};
static MP_DEFINE_CONST_DICT(beat_globals, beat_globals_table);
const mp_obj_module_t beat_module = {.base = {&mp_type_module}, .globals = (mp_obj_dict_t*)&beat_globals};
MP_REGISTER_MODULE(MP_QSTR_beat, beat_module);
