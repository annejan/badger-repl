// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// >>> import this, >>> import antigravity, >>> help()

#include "grains.h"
#include "plat.h"
#include "py/obj.h"
#include "py/runtime.h"

// No line of these is longer than the 50 characters of the screen, and with the
// line that was typed and the next prompt all of it fits

static mp_obj_t this_init(void) {
    mp_printf(&mp_plat_print,
        "The Zen of badge.team\n"
        "\n"
        "Blinking is better than finished.\n"
        "Finished is better than next year.\n"
        "It was the solder. Unless it was the software.\n"
        "She says it was the solder.\n"
        "There should be one obvious way to wear it.\n"
        "It is not obvious until you find the lanyard.\n"
        "If it is hard to explain, dig deeper.\n"
        "Errata are one honking great idea.\n");
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_0(this_init_obj, this_init);
static const mp_rom_map_elem_t this_table[] = {
    {MP_ROM_QSTR(MP_QSTR___name__), MP_ROM_QSTR(MP_QSTR_this)},
    {MP_ROM_QSTR(MP_QSTR___init__), MP_ROM_PTR(&this_init_obj)},
};
static MP_DEFINE_CONST_DICT(this_globals, this_table);
const mp_obj_module_t this_module = {.base = {&mp_type_module}, .globals = (mp_obj_dict_t*)&this_globals};
MP_REGISTER_MODULE(MP_QSTR_this, this_module);

static mp_obj_t antigravity_init(void) {  // runs at each import, so the next one brings all down again
    plat_lock();
    const bool up = grains_gravity_now() >= 0;
    grains_gravity(up ? -1 : 1);
    plat_unlock();
    if (up) mp_printf(&mp_plat_print, "to come down: import it again\n");
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_0(antigravity_init_obj, antigravity_init);
static const mp_rom_map_elem_t antigravity_table[] = {
    {MP_ROM_QSTR(MP_QSTR___name__), MP_ROM_QSTR(MP_QSTR_antigravity)},
    {MP_ROM_QSTR(MP_QSTR___init__), MP_ROM_PTR(&antigravity_init_obj)},
};
static MP_DEFINE_CONST_DICT(antigravity_globals, antigravity_table);
const mp_obj_module_t antigravity_module = {.base = {&mp_type_module}, .globals = (mp_obj_dict_t*)&antigravity_globals};
MP_REGISTER_MODULE(MP_QSTR_antigravity, antigravity_module);

static mp_obj_t help(size_t n, const mp_obj_t* a) {  // whatever it is about
    (void)n, (void)a;
    mp_printf(&mp_plat_print,
        "b = Badger()  b.dig()  b.left(50)  b.jump()\n"
        "b.say('hi')  b.hat()  b.stop()\n"
        "import world  world.years()  world.gravity(-1)\n"
        "world.fill(world.sand, 0, 0, 400, 50)\n"
        "world.blob(world.fire, 200, 50, 20)\n"
        "import beat  beat.song(3) beat.show() beat.stop()\n"
        "beat.play('kick', 'x..x..x.')  beat.tempo(140)\n"
        "import snake  snake.play()  snake.feed('hi')\n"
        "world.sign('you')  world.fireworks()  world.tilt()\n"
        "ate a word? snake.burp()  snake.friend()  F1: film\n"
        "dig up is not a command\n");
    return mp_const_none;
}
// repl.c gives it its name
static const qstr names[] __attribute__((unused)) = {MP_QSTR_help};
MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(help_obj, 0, 1, help);
