// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// >>> b = Badger(). There is one; nothing here waits for him

#include "badger.h"

#include <string.h>

#include "fun.h"
#include "plat.h"
#include "py/obj.h"
#include "py/runtime.h"
#include "repl.h"
#include "round.h"

const mp_obj_type_t badger_type;
static const mp_obj_base_t the_badger = {&badger_type};
extern const mp_obj_module_t badger_module;

static int number(mp_obj_t o) {  // what does not fit becomes the largest that does
    const mp_int_t n = mp_obj_get_int(o);
    return n > 30000 ? 30000 : n < -30000 ? -30000 : (int)n;
}
static mp_obj_t badger_make(const mp_obj_type_t* type, size_t n, size_t kw, const mp_obj_t* a) {  // Badger([x])
    (void)type;
    repl_guard("Badger");
    mp_arg_check_num(n, kw, 0, 1, false);
    const int x = n > 0 ? number(a[0]) : 200;
    plat_lock();
    badger_drop(x);
    plat_unlock();
    return MP_OBJ_FROM_PTR(&the_badger);
}
static void where(int* x, int* y) {
    *x = *y = 0;
    plat_lock();
    badger_where(x, y);
    plat_unlock();
}
static void badger_print(const mp_print_t* print, mp_obj_t self, mp_print_kind_t kind) {
    (void)self, (void)kind;
    plat_lock();
    fun_named();
    plat_unlock();
    mp_print_str(print, "badger");
}

// ---- badger.think = f, or b.think: f(b) runs when he wonders what to do
// (badger_minded() in src/badger.c), between lines (repl.c). What it tells him he
// does. An error: he is puzzled, and has his own brain again. None or del: the same
MP_REGISTER_ROOT_POINTER(mp_obj_t badger_brain);

static bool brain(qstr name, mp_obj_t* dest) {  // think: true when it was that
    if (name != MP_QSTR_think) return false;
    if (dest[0] == MP_OBJ_NULL) {
        dest[0] = MP_STATE_VM(badger_brain) != MP_OBJ_NULL ? MP_STATE_VM(badger_brain) : mp_const_none;
        return true;
    }
    mp_obj_t f = dest[1] == mp_const_none ? MP_OBJ_NULL : dest[1];
    if (f != MP_OBJ_NULL && !mp_obj_is_callable(f)) mp_raise_TypeError(MP_ERROR_TEXT("badger.think = a function that takes him, or None"));
    MP_STATE_VM(badger_brain) = f;
    plat_lock();
    badger_minded(f != MP_OBJ_NULL);
    plat_unlock();
    dest[0] = MP_OBJ_NULL;
    return true;
}
void modbadger_reset(void) {  // repl.c: a new Python
    MP_STATE_VM(badger_brain) = MP_OBJ_NULL;
    mp_store_global(MP_QSTR_badger, MP_OBJ_FROM_PTR(&badger_module));  // without an import
}
void modbadger_think(void) {  // repl.c, between lines
    const mp_obj_t f = MP_STATE_VM(badger_brain);
    if (f == MP_OBJ_NULL) return;
    plat_lock();
    const bool now = badger_wonders();
    plat_unlock();
    if (!now) return;
    nlr_buf_t nlr;
    repl_think();
    if (nlr_push(&nlr) == 0) {
        mp_call_function_1(f, MP_OBJ_FROM_PTR(&the_badger));
        nlr_pop();
        return;
    }
    repl_fumble(MP_OBJ_FROM_PTR(nlr.ret_val), "badger.think");
    MP_STATE_VM(badger_brain) = MP_OBJ_NULL;
    plat_lock();
    badger_minded(false);
    badger_puzzled();
    plat_unlock();
}

static void badger_attr(mp_obj_t self, qstr name, mp_obj_t* dest) {
    (void)self;
    if (brain(name, dest)) return;
    if (dest[0] != MP_OBJ_NULL) return;  // only to read
    if (name != MP_QSTR_x && name != MP_QSTR_y) {
        dest[1] = MP_OBJ_SENTINEL;  // a method
        return;
    }
    int x, y;
    where(&x, &y);
    dest[0] = MP_OBJ_NEW_SMALL_INT(name == MP_QSTR_x ? x : y);
}

static int pixels(mp_obj_t o) {
    const int n = number(o);
    return n < 0 ? 0 : n;
}
static void go(int dir, size_t n, const mp_obj_t* a) {
    const int px = n > 1 ? pixels(a[1]) : -1;
    plat_lock();
    if (!repl_thinks() || !badger_doing(false, dir)) badger_walk(dir, px);  // a brain says it again and again
    plat_unlock();
}
static mp_obj_t badger_left(size_t n, const mp_obj_t* a) {  // left([px])
    repl_guard("left");
    go(-1, n, a);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(badger_left_obj, 1, 2, badger_left);
static mp_obj_t badger_right(size_t n, const mp_obj_t* a) {  // right([px])
    repl_guard("right");
    go(1, n, a);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(badger_right_obj, 1, 2, badger_right);

static mp_obj_t badger_dig_(size_t n, const mp_obj_t* a) {  // dig(['left' or 'right' or 'down'][, px])
    repl_guard("dig");
    int dir = 0, px = -1;
    for (size_t i = 1; i < n; i++) {
        if (!mp_obj_is_str(a[i])) {
            px = pixels(a[i]);
            continue;
        }
        const char* to = mp_obj_str_get_str(a[i]);  // not a qstr: those stay in memory
        dir = strcmp(to, "left") == 0 ? -1 : strcmp(to, "right") == 0 ? 1 : 0;
        if (dir == 0 && strcmp(to, "down") != 0) mp_raise_ValueError(MP_ERROR_TEXT("dig('left'), dig('right') or dig()"));
    }
    plat_lock();
    if (!repl_thinks() || !badger_doing(true, dir)) badger_dig(dir, px);
    plat_unlock();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(badger_dig_obj, 1, 3, badger_dig_);

static mp_obj_t badger_jump_(mp_obj_t self) {
    (void)self;
    repl_guard("jump");
    plat_lock();
    badger_jump();
    plat_unlock();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(badger_jump_obj, badger_jump_);
static mp_obj_t badger_stop_(mp_obj_t self) {
    (void)self;
    repl_guard("stop");
    plat_lock();
    badger_stop();
    plat_unlock();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(badger_stop_obj, badger_stop_);
static mp_obj_t badger_say_(mp_obj_t self, mp_obj_t what) {  // say(anything)
    (void)self;
    if (!mp_obj_is_str(what)) what = mp_call_function_1(MP_OBJ_FROM_PTR(&mp_type_str), what);
    size_t      len;
    const char* text = mp_obj_str_get_data(what, &len);
    plat_lock();
    if (repl_whole("say")) badger_say(text, len);
    else fun_mute(text, len);  // his mouth moves
    plat_unlock();
    repl_guard("say");
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(badger_say_obj, badger_say_);

static mp_obj_t badger_hat_(size_t n, const mp_obj_t* a) {  // hat([True or False])
    repl_guard("hat");
    const bool on = n < 2 || mp_obj_is_true(a[1]);
    plat_lock();
    badger_hat(on);
    plat_unlock();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(badger_hat_obj, 1, 2, badger_hat_);

static mp_obj_t badger_visit_(size_t n, const mp_obj_t* a) {  // visit([2022 or 2017 or 2027]): into the other badges. Which are there
    repl_guard("visit");
    static const int year[] = {[LINE_MCH2022] = 2022, [LINE_SHA2017] = 2017, [LINE_STAR] = 2027};
    const int        to = n > 1 ? number(a[1]) : 0;
    mp_obj_t         there = mp_obj_new_list(0, NULL);
    for (int w = LINE_MCH2022; w <= LINE_STAR; w++) {
        if (to != 0 && to != year[w]) continue;
        plat_lock();
        const int is = round_visit(w);
        plat_unlock();
        if (is > 0) mp_obj_list_append(there, MP_OBJ_NEW_SMALL_INT(year[w]));
    }
    return there;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(badger_visit_obj, 1, 2, badger_visit_);

static const mp_rom_map_elem_t badger_locals_table[] = {
    {MP_ROM_QSTR(MP_QSTR_left), MP_ROM_PTR(&badger_left_obj)},
    {MP_ROM_QSTR(MP_QSTR_right), MP_ROM_PTR(&badger_right_obj)},
    {MP_ROM_QSTR(MP_QSTR_dig), MP_ROM_PTR(&badger_dig_obj)},
    {MP_ROM_QSTR(MP_QSTR_jump), MP_ROM_PTR(&badger_jump_obj)},
    {MP_ROM_QSTR(MP_QSTR_stop), MP_ROM_PTR(&badger_stop_obj)},
    {MP_ROM_QSTR(MP_QSTR_say), MP_ROM_PTR(&badger_say_obj)},
    {MP_ROM_QSTR(MP_QSTR_hat), MP_ROM_PTR(&badger_hat_obj)},
    {MP_ROM_QSTR(MP_QSTR_visit), MP_ROM_PTR(&badger_visit_obj)},
};
static MP_DEFINE_CONST_DICT(badger_locals, badger_locals_table);
MP_DEFINE_CONST_OBJ_TYPE(badger_type, MP_QSTR_Badger, MP_TYPE_FLAG_NONE, make_new, badger_make, print, badger_print, attr, badger_attr, locals_dict, &badger_locals);

static const mp_rom_map_elem_t badger_globals_table[] = {
    {MP_ROM_QSTR(MP_QSTR___name__), MP_ROM_QSTR(MP_QSTR_badger)},
    {MP_ROM_QSTR(MP_QSTR_Badger), MP_ROM_PTR(&badger_type)},
};
static MP_DEFINE_CONST_DICT(badger_globals, badger_globals_table);
const mp_obj_module_t badger_module = {.base = {&mp_type_module}, .globals = (mp_obj_dict_t*)&badger_globals};
MP_REGISTER_MODULE(MP_QSTR_badger, badger_module);
void badger_module_attr(mp_obj_t self, qstr name, mp_obj_t* dest);  // MicroPython's own table knows it
void badger_module_attr(mp_obj_t self, qstr name, mp_obj_t* dest) {  // badger.think
    (void)self;
    brain(name, dest);
}
MP_REGISTER_MODULE_DELEGATION(badger_module, badger_module_attr);
