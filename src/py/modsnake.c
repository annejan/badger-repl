// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// >>> import snake
//
// No repl_guard() here: the snek does not eat her own names.

#include "badger.h"
#include "demo.h"
#include "history.h"
#include "plat.h"
#include "play.h"
#include "py/obj.h"
#include "py/runtime.h"
#include "repl.h"
#include "snake.h"

static mp_obj_t feed(mp_obj_t text) {
    size_t      len;
    const char* s = mp_obj_str_get_data(text, &len);
    plat_lock();
    snake_feed(s, len);
    plat_unlock();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(feed_obj, feed);

static mp_obj_t length(void) {
    plat_lock();
    const int n = snake_length();
    plat_unlock();
    return MP_OBJ_NEW_SMALL_INT(n);
}
static MP_DEFINE_CONST_FUN_OBJ_0(length_obj, length);

static mp_obj_t go(mp_obj_t to_x, mp_obj_t to_y) {
    const int x = mp_obj_get_int(to_x), y = mp_obj_get_int(to_y);
    plat_lock();
    snake_go(x, y);
    plat_unlock();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(go_obj, go);

static mp_obj_t to_friend(void) {
    plat_lock();
    snake_friend();
    plat_unlock();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_0(friend_obj, to_friend);

static mp_obj_t burp(void) {  // the word that was missed last comes back
    plat_lock();
    snake_burp();
    plat_unlock();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_0(burp_obj, burp);

static mp_obj_t play(void) {  // the game; its score is the answer
    plat_lock();
    const bool bare = play_bare();
    if (bare) demo_look(0);
    plat_unlock();
    for (int part = 0, more = bare; more; part++) {  // nothing to dig in: the ten years
        plat_lock();
        more = history_fill(10, part);
        plat_unlock();
        repl_pending();
    }
    plat_lock();
    int x, y;
    if (!badger_where(&x, &y)) badger_drop(290);  // somebody has to look
    play_start();
    plat_unlock();
    nlr_buf_t nlr;
    if (nlr_push(&nlr) == 0) {
        while (play_on()) {
            repl_pending();
            plat_sleep_ms(2);
        }
        nlr_pop();
    } else {  // Ctrl-C, or the film begins
        plat_lock();
        play_quit();
        plat_unlock();
        nlr_jump(nlr.ret_val);
    }
    plat_lock();
    const int n = play_score();
    plat_unlock();
    return MP_OBJ_NEW_SMALL_INT(n);
}
static MP_DEFINE_CONST_FUN_OBJ_0(play_obj, play);

static mp_obj_t attribute(mp_obj_t name) {  // snake.best changes, and this table does not
    if (mp_obj_str_get_qstr(name) != MP_QSTR_best) return MP_OBJ_NULL;  // there is none: the import asks for __init__
    plat_lock();
    const int n = play_best();
    plat_unlock();
    return MP_OBJ_NEW_SMALL_INT(n);
}
static MP_DEFINE_CONST_FUN_OBJ_1(attribute_obj, attribute);

static const mp_rom_map_elem_t snake_globals_table[] = {
    {MP_ROM_QSTR(MP_QSTR___name__), MP_ROM_QSTR(MP_QSTR_snake)},
    {MP_ROM_QSTR(MP_QSTR_feed), MP_ROM_PTR(&feed_obj)},
    {MP_ROM_QSTR(MP_QSTR_length), MP_ROM_PTR(&length_obj)},
    {MP_ROM_QSTR(MP_QSTR_go), MP_ROM_PTR(&go_obj)},
    {MP_ROM_QSTR(MP_QSTR_friend), MP_ROM_PTR(&friend_obj)},
    {MP_ROM_QSTR(MP_QSTR_burp), MP_ROM_PTR(&burp_obj)},
    {MP_ROM_QSTR(MP_QSTR_play), MP_ROM_PTR(&play_obj)},
    {MP_ROM_QSTR(MP_QSTR___getattr__), MP_ROM_PTR(&attribute_obj)},
};
static MP_DEFINE_CONST_DICT(snake_globals, snake_globals_table);
const mp_obj_module_t snake_module = {.base = {&mp_type_module}, .globals = (mp_obj_dict_t*)&snake_globals};
MP_REGISTER_MODULE(MP_QSTR_snake, snake_module);
