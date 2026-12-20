// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// >>> import world: what one can type about the ground

#include "grains.h"
#include "py/obj.h"
#include "py/runtime.h"

static mp_obj_t world_fill(size_t n, const mp_obj_t* a) {  // fill(kind[, x, y, w, h])
    if (n == 1) grains_fill(mp_obj_get_int(a[0]), 0, 0, WORLD_W, WORLD_H);
    else if (n == 5) grains_fill(mp_obj_get_int(a[0]), mp_obj_get_int(a[1]), mp_obj_get_int(a[2]), mp_obj_get_int(a[3]), mp_obj_get_int(a[4]));
    else mp_raise_TypeError(MP_ERROR_TEXT("fill(kind) or fill(kind, x, y, w, h)"));
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(world_fill_obj, 1, 5, world_fill);

static mp_obj_t world_blob(size_t n, const mp_obj_t* a) {  // blob(kind, x, y, r)
    (void)n;
    grains_blob(mp_obj_get_int(a[0]), mp_obj_get_int(a[1]), mp_obj_get_int(a[2]), mp_obj_get_int(a[3]));
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(world_blob_obj, 4, 4, world_blob);

static mp_obj_t world_gravity(mp_obj_t g) {
    grains_gravity(mp_obj_get_int(g));
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(world_gravity_obj, world_gravity);

static const mp_rom_map_elem_t world_globals_table[] = {
    {MP_ROM_QSTR(MP_QSTR___name__), MP_ROM_QSTR(MP_QSTR_world)},
    {MP_ROM_QSTR(MP_QSTR_fill), MP_ROM_PTR(&world_fill_obj)},
    {MP_ROM_QSTR(MP_QSTR_blob), MP_ROM_PTR(&world_blob_obj)},
    {MP_ROM_QSTR(MP_QSTR_gravity), MP_ROM_PTR(&world_gravity_obj)},
    {MP_ROM_QSTR(MP_QSTR_W), MP_ROM_INT(WORLD_W)},
    {MP_ROM_QSTR(MP_QSTR_H), MP_ROM_INT(WORLD_H)},
    {MP_ROM_QSTR(MP_QSTR_air), MP_ROM_INT(G_AIR)},
    {MP_ROM_QSTR(MP_QSTR_dirt), MP_ROM_INT(G_DIRT)},
    {MP_ROM_QSTR(MP_QSTR_sand), MP_ROM_INT(G_SAND)},
    {MP_ROM_QSTR(MP_QSTR_water), MP_ROM_INT(G_WATER)},
    {MP_ROM_QSTR(MP_QSTR_stone), MP_ROM_INT(G_STONE)},
};
static MP_DEFINE_CONST_DICT(world_globals, world_globals_table);
const mp_obj_module_t world_module = {.base = {&mp_type_module}, .globals = (mp_obj_dict_t*)&world_globals};
MP_REGISTER_MODULE(MP_QSTR_world, world_module);
