// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// >>> import time: sleep, sleep_ms, ticks_ms

#include "plat.h"
#include "py/obj.h"
#include "py/runtime.h"
#include "repl.h"

static void wait_ms(mp_int_t ms) {
    const uint32_t start = plat_ms();
    while ((mp_int_t)(plat_ms() - start) < ms) {
        repl_pending();  // Ctrl-C
        plat_sleep_ms(5);
    }
}
static mp_obj_t time_sleep(mp_obj_t s) {
    wait_ms((mp_int_t)(mp_obj_get_float(s) * 1000));
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(time_sleep_obj, time_sleep);
static mp_obj_t time_sleep_ms(mp_obj_t ms) {
    wait_ms(mp_obj_get_int(ms));
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(time_sleep_ms_obj, time_sleep_ms);
static mp_obj_t time_ticks_ms(void) {
    return MP_OBJ_NEW_SMALL_INT(plat_ms() & 0x3fffffff);
}
static MP_DEFINE_CONST_FUN_OBJ_0(time_ticks_ms_obj, time_ticks_ms);

static const mp_rom_map_elem_t time_globals_table[] = {
    {MP_ROM_QSTR(MP_QSTR___name__), MP_ROM_QSTR(MP_QSTR_time)},
    {MP_ROM_QSTR(MP_QSTR_sleep), MP_ROM_PTR(&time_sleep_obj)},
    {MP_ROM_QSTR(MP_QSTR_sleep_ms), MP_ROM_PTR(&time_sleep_ms_obj)},
    {MP_ROM_QSTR(MP_QSTR_ticks_ms), MP_ROM_PTR(&time_ticks_ms_obj)},
};
// Names that repl.c uses: only code in this folder is read for names
static const qstr names[] __attribute__((unused)) = {MP_QSTR_exit, MP_QSTR_quit, MP_QSTR_snake, MP_QSTR_Badger};
static MP_DEFINE_CONST_DICT(time_globals, time_globals_table);
const mp_obj_module_t time_module = {.base = {&mp_type_module}, .globals = (mp_obj_dict_t*)&time_globals};
MP_REGISTER_MODULE(MP_QSTR_time, time_module);
