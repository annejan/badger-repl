// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// >>> import world: what one can type about the ground

#include <string.h>

#include "badger.h"
#include "critter.h"
#include "demo.h"
#include "finale.h"
#include "history.h"
#include "plat.h"
#include "py/obj.h"
#include "py/runtime.h"
#include "repl.h"
#include "show.h"
#include "ride.h"
#include "space.h"

// The lock is not fair: a loop that takes it again and again would stop the picture
static void let_go(void) {
    static uint32_t last;
    plat_unlock();
    if (plat_ms() - last < 4) return;
    plat_sleep_ms(1);
    last = plat_ms();
}
// Far out is far enough: sums of these stay in an int
static int number(mp_obj_t a) {
    const mp_int_t n = mp_obj_get_int(a), far = 1 << 29;
    return (int)(n < -far ? -far : n > far ? far : n);
}
static int kind(mp_obj_t a) {
    const int k = number(a);
    if (k < 0 || k >= G_KINDS) mp_raise_ValueError(MP_ERROR_TEXT("no such grain"));
    return k;
}

static mp_obj_t world_fill(size_t n, const mp_obj_t* a) {  // fill(kind[, x, y, w, h])
    repl_guard("fill");
    if (n != 1 && n != 5) mp_raise_TypeError(MP_ERROR_TEXT("fill(kind) or fill(kind, x, y, w, h)"));
    int v[5] = {0, 0, 0, WORLD_W, WORLD_H};
    v[0] = kind(a[0]);
    for (size_t i = 1; i < n; i++) v[i] = number(a[i]);
    plat_lock();
    grains_fill(v[0], v[1], v[2], v[3], v[4]);
    let_go();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(world_fill_obj, 1, 5, world_fill);

static mp_obj_t world_blob(size_t n, const mp_obj_t* a) {  // blob(kind, x, y, r)
    repl_guard("blob");
    int v[4];
    v[0] = kind(a[0]);
    for (size_t i = 1; i < n; i++) v[i] = number(a[i]);
    plat_lock();
    grains_blob(v[0], v[1], v[2], v[3]);
    let_go();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(world_blob_obj, 4, 4, world_blob);

static mp_obj_t world_gravity(mp_obj_t g) {
    repl_guard("gravity");
    const int way = number(g);
    plat_lock();
    grains_gravity(way);
    let_go();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(world_gravity_obj, world_gravity);

static mp_obj_t world_look(mp_obj_t y) {  // look(row): the camera goes there
    repl_guard("look");
    const int row = number(y);
    plat_lock();
    demo_look(row);
    let_go();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(world_look_obj, world_look);

static void years(int back) {
    for (int part = 0, more = true; more; part++) {  // not all at once: the picture goes on
        plat_lock();
        more = history_fill(back, part);
        let_go();
        repl_pending();  // Ctrl-C
    }
}
static mp_obj_t world_years(size_t n, const mp_obj_t* a) {  // years([n]): the layers of the last n years; all
    repl_guard("years");
    years(n > 0 ? number(a[0]) : 10);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(world_years_obj, 0, 1, world_years);

static mp_obj_t world_hotel(void) {  // the neon of Hacker Hotel
    repl_guard("hotel");
    plat_lock();
    grains_hotel();
    let_go();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_0(world_hotel_obj, world_hotel);

static mp_obj_t world_let_go(void) {  // all neon falls down
    repl_guard("let_go");
    plat_lock();
    grains_let_go();
    let_go();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_0(world_let_go_obj, world_let_go);

static mp_obj_t world_dimensions(size_t n, const mp_obj_t* a) {  // dimensions([n]): how many there are; 3: into the television, 2: back
    repl_guard("dimensions");
    const int want = n > 0 ? number(a[0]) : 0;
    if (n > 0 && want != 2 && want != 3) mp_raise_ValueError(MP_ERROR_TEXT("2 or 3"));
    plat_lock();
    if (n > 0) space_go(want == 3);
    const int are = space_dimensions();
    let_go();
    return n > 0 ? mp_const_none : MP_OBJ_NEW_SMALL_INT(are);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(world_dimensions_obj, 0, 1, world_dimensions);

static mp_obj_t world_sign(mp_obj_t text) {  // sign('name'): in neon
    repl_guard("sign");
    const char* t = mp_obj_str_get_str(text);
    plat_lock();
    show_sign(t);
    let_go();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(world_sign_obj, world_sign);

static mp_obj_t world_fireworks(size_t n, const mp_obj_t* a) {  // fireworks([rockets])
    repl_guard("fireworks");
    const int many = n > 0 ? number(a[0]) : 5;
    plat_lock();
    show_fireworks(many);
    let_go();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(world_fireworks_obj, 0, 1, world_fireworks);

// tilt(): the sand follows how one holds the badge; tilt(n): as if it hangs, -8 left to 8 right; 0: level
static mp_obj_t world_tilt(size_t n, const mp_obj_t* a) {
    repl_guard("tilt");
    const int lean = n > 0 ? number(a[0]) : 0;
    plat_lock();
    demo_tilt(n == 0);
    grains_lean(lean);
    let_go();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(world_tilt_obj, 0, 1, world_tilt);
static mp_obj_t world_the_end(void) {  // the two, and who made them
    repl_guard("the_end");
    plat_lock();
    finale_start();
    let_go();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_0(world_the_end_obj, world_the_end);
static mp_obj_t world_ride(void) {  // on the hoverboard, with the arrows
    repl_guard("ride");
    plat_lock();
    int air = 0;  // without a ground there is nothing to ride through
    for (int y = GROUND + 20; y < WORLD_H; y += 16)
        for (int x = 120; x < 280; x += 16) air += grains_at(x, y) == G_AIR;
    const bool empty = air > (WORLD_H - GROUND) / 16 * 10 * 2 / 3;
    let_go();
    if (empty) years(10);
    plat_lock();
    space_ride();
    let_go();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_0(world_ride_obj, world_ride);

// ---- spawn(generator[, x]): a critter in the ground (src/critter.c). Each step it
// takes the generator's next: 'left', 'right', 'up', 'down', 'dig', 'jump', a kind
// of grain (world.sand or 'sand') that it drops, (dx, dy), or None to wait. When it
// ends: a puff. An error: it pops. Its number comes back
MP_REGISTER_ROOT_POINTER(mp_obj_t world_critters[CRITTERS]);

static mp_obj_t world_spawn(size_t n, const mp_obj_t* a) {
    const mp_obj_t it = mp_getiter(a[0], NULL);
    int            x  = n > 1 ? number(a[1]) : -1;
    plat_lock();
    if (x < 0) {
        int y;
        x = badger_where(&x, &y) ? x + (x < WORLD_W / 2 ? 30 : -30) : WORLD_W / 2;
    }
    const int i = critter_new(x);
    let_go();
    if (i < 0) mp_raise_msg_varg(&mp_type_RuntimeError, MP_ERROR_TEXT("%d critters are enough"), CRITTERS);
    MP_STATE_VM(world_critters)[i] = it;
    return MP_OBJ_NEW_SMALL_INT(i);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(world_spawn_obj, 1, 2, world_spawn);

static const char* const doing[] = {[DO_LEFT] = "left", [DO_RIGHT] = "right", [DO_UP] = "up", [DO_DOWN] = "down", [DO_DIG] = "dig", [DO_JUMP] = "jump"};
static const char* const kinds[G_KINDS] = {"air", "dirt", "sand", "water", "stone", "fire", "wood", "bone", "letter", "neon", "crystal"};
// What it said, as a step: what, a, b
static void heard(mp_obj_t said, int* step) {
    step[0] = DO_NOTHING;
    if (said == mp_const_none) return;
    if (mp_obj_is_int(said)) {
        step[0] = DO_DROP, step[1] = kind(said);
        return;
    }
    if (mp_obj_is_str(said)) {
        const char* s = mp_obj_str_get_str(said);
        for (int i = DO_LEFT; i <= DO_JUMP; i++)
            if (strcmp(s, doing[i]) == 0) step[0] = i;
        for (int k = 1; k < G_KINDS; k++)
            if (strcmp(s, kinds[k]) == 0) step[0] = DO_DROP, step[1] = k;
        if (step[0] != DO_NOTHING) return;
    } else if (mp_obj_is_type(said, &mp_type_tuple)) {
        size_t    len;
        mp_obj_t* to;
        mp_obj_tuple_get(said, &len, &to);
        if (len == 2) {
            step[0] = DO_MOVE, step[1] = number(to[0]), step[2] = number(to[1]);
            return;
        }
    }
    mp_raise_ValueError(MP_ERROR_TEXT("'left', 'right', 'up', 'down', 'dig', 'jump', a grain, (dx, dy) or None"));
}
void modworld_reset(void) {  // repl.c: a new Python
    for (int i = 0; i < CRITTERS; i++) MP_STATE_VM(world_critters)[i] = MP_OBJ_NULL;
}
void modworld_critters(void) {  // repl.c, between lines
    for (int i = 0; i < CRITTERS; i++) {
        const mp_obj_t it = MP_STATE_VM(world_critters)[i];
        if (it == MP_OBJ_NULL) continue;
        plat_lock();
        const bool now = critter_asks(i);
        plat_unlock();
        if (!now) continue;
        int       step[3] = {DO_NOTHING, 0, 0};
        nlr_buf_t nlr;
        repl_think();
        if (nlr_push(&nlr) == 0) {
            const mp_obj_t said = mp_iternext(it);
            if (said == MP_OBJ_STOP_ITERATION) step[0] = DO_END;
            else heard(said, step);
            nlr_pop();
        } else {
            repl_fumble(MP_OBJ_FROM_PTR(nlr.ret_val), "world.spawn");
            step[0] = DO_POP;
        }
        if (step[0] == DO_END || step[0] == DO_POP) MP_STATE_VM(world_critters)[i] = MP_OBJ_NULL;
        plat_lock();
        critter_do(i, step[0], step[1], step[2]);
        plat_unlock();
    }
}

// world.score and world.best are not in the table: they change
void world_attr(mp_obj_t self, qstr name, mp_obj_t* dest);  // MicroPython's own table knows it
void world_attr(mp_obj_t self, qstr name, mp_obj_t* dest) {
    (void)self;
    const bool is_score = name == MP_QSTR_score;
    if (!is_score && name != MP_QSTR_best) return;
    if (dest[0] == MP_OBJ_NULL) {  // somebody asks
        if (is_score) repl_guard("score");
        plat_lock();
        const int n = is_score ? ride_score() : ride_best();
        let_go();
        dest[0] = mp_obj_new_int(n);
        return;
    }
    if (dest[1] == MP_OBJ_NULL) return;  // del
    if (!is_score) mp_raise_ValueError(MP_ERROR_TEXT("for that one you must ride"));
    repl_guard("score");
    const int to = number(dest[1]);
    plat_lock();
    const char* say = ride_cheat(to);
    let_go();
    dest[0] = MP_OBJ_NULL;
    mp_printf(&mp_plat_print, "%s\n", say);
}

static const mp_rom_map_elem_t world_globals_table[] = {
    {MP_ROM_QSTR(MP_QSTR___name__), MP_ROM_QSTR(MP_QSTR_world)},
    {MP_ROM_QSTR(MP_QSTR_fill), MP_ROM_PTR(&world_fill_obj)},
    {MP_ROM_QSTR(MP_QSTR_blob), MP_ROM_PTR(&world_blob_obj)},
    {MP_ROM_QSTR(MP_QSTR_gravity), MP_ROM_PTR(&world_gravity_obj)},
    {MP_ROM_QSTR(MP_QSTR_look), MP_ROM_PTR(&world_look_obj)},
    {MP_ROM_QSTR(MP_QSTR_years), MP_ROM_PTR(&world_years_obj)},
    {MP_ROM_QSTR(MP_QSTR_hotel), MP_ROM_PTR(&world_hotel_obj)},
    {MP_ROM_QSTR(MP_QSTR_let_go), MP_ROM_PTR(&world_let_go_obj)},
    {MP_ROM_QSTR(MP_QSTR_dimensions), MP_ROM_PTR(&world_dimensions_obj)},
    {MP_ROM_QSTR(MP_QSTR_sign), MP_ROM_PTR(&world_sign_obj)},
    {MP_ROM_QSTR(MP_QSTR_fireworks), MP_ROM_PTR(&world_fireworks_obj)},
    {MP_ROM_QSTR(MP_QSTR_tilt), MP_ROM_PTR(&world_tilt_obj)},
    {MP_ROM_QSTR(MP_QSTR_the_end), MP_ROM_PTR(&world_the_end_obj)},
    {MP_ROM_QSTR(MP_QSTR_ride), MP_ROM_PTR(&world_ride_obj)},
    {MP_ROM_QSTR(MP_QSTR_spawn), MP_ROM_PTR(&world_spawn_obj)},
    {MP_ROM_QSTR(MP_QSTR_neon), MP_ROM_INT(G_NEON)},
    {MP_ROM_QSTR(MP_QSTR_W), MP_ROM_INT(WORLD_W)},
    {MP_ROM_QSTR(MP_QSTR_H), MP_ROM_INT(WORLD_H)},
    {MP_ROM_QSTR(MP_QSTR_air), MP_ROM_INT(G_AIR)},
    {MP_ROM_QSTR(MP_QSTR_dirt), MP_ROM_INT(G_DIRT)},
    {MP_ROM_QSTR(MP_QSTR_sand), MP_ROM_INT(G_SAND)},
    {MP_ROM_QSTR(MP_QSTR_water), MP_ROM_INT(G_WATER)},
    {MP_ROM_QSTR(MP_QSTR_stone), MP_ROM_INT(G_STONE)},
    {MP_ROM_QSTR(MP_QSTR_fire), MP_ROM_INT(G_FIRE)},
    {MP_ROM_QSTR(MP_QSTR_wood), MP_ROM_INT(G_WOOD)},
    {MP_ROM_QSTR(MP_QSTR_bone), MP_ROM_INT(G_BONE)},
    {MP_ROM_QSTR(MP_QSTR_letter), MP_ROM_INT(G_LETTER)},
};
static MP_DEFINE_CONST_DICT(world_globals, world_globals_table);
const mp_obj_module_t world_module = {.base = {&mp_type_module}, .globals = (mp_obj_dict_t*)&world_globals};
MP_REGISTER_MODULE(MP_QSTR_world, world_module);
MP_REGISTER_MODULE_DELEGATION(world_module, world_attr);
