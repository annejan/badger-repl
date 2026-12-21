// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT

#include "repl.h"

#include <stdatomic.h>
#include <string.h>

#include "badger.h"
#include "critter.h"
#include "demo.h"
#include "fault.h"
#include "finale.h"
#include "fun.h"
#include "plat.h"
#include "play.h"
#include "py/builtin.h"
#include "py/compile.h"
#include "py/gc.h"
#include "py/repl.h"
#include "py/runtime.h"
#include "py/stackctrl.h"
#include "score.h"
#include "shared/runtime/gchelper.h"
#include "show.h"
#include "snake.h"
#include "sound.h"
#include "space.h"
#include "term.h"
#include "wake.h"

#define HEAP  (512 * 1024)
#define STACK (32 * 1024)

static char        source[2048];  // the lines of one statement: Python's while waiting
static atomic_bool waiting, busy, reset;

static bool eaten[32], asked;  // asked: he wanted to leave once already
static int  missed, last;      // words that do not work: one that was asked for, one that went last
static const char* const words[] = {"fill", "blob", "gravity", "years", "look", "Badger", "dig", "left", "right", "stop", "jump", "say", "hat", "hotel", "let_go", "sign", "fireworks", "tilt", "dimensions", "play", "tempo", "song", "swing", "filter", "show", "the_end", "ride", "score", "visit"};
#define WORDS ((int)(sizeof(words) / sizeof(words[0])))
void repl_break(const char* word) {
    for (int i = 0; i < WORDS; i++)
        if (strcmp(words[i], word) == 0) eaten[i] = true, last = i;
}
bool repl_whole(const char* word) {
    for (int i = 0; i < WORDS; i++)
        if (strcmp(words[i], word) == 0) return !eaten[i];
    return false;
}
void repl_heal(void) {
    memset(eaten, 0, sizeof(eaten));
}
const char* repl_missed(void) {
    if (eaten[missed]) return words[missed];
    if (eaten[last]) return words[last];
    for (int i = 0; i < WORDS; i++)
        if (eaten[i]) return words[i];
    return NULL;
}
void repl_mend(const char* word) {
    for (int i = 0; i < WORDS; i++)
        if (strcmp(words[i], word) == 0) eaten[i] = false;
}
void repl_guard(const char* word) {
    bool is = false;
    plat_lock();
    for (int i = 0; i < WORDS; i++)
        if (eaten[i] && strcmp(words[i], word) == 0) is = true, missed = i;
    plat_unlock();
    if (is) mp_raise_msg_varg(&mp_type_NameError, MP_ERROR_TEXT("the snake ate '%s'"), word);
}

void repl_run(const char* line) {
    const size_t have = strlen(source), more = strlen(line);
    if (have + more + 2 > sizeof(source)) {
        source[0] = '\0';
        term_write("too long\n", 9);
        term_prompt(false);
        return;
    }
    // no newline at the end: an empty line then ends a block
    if (have > 0) strcat(source, "\n");
    strcat(source, line);
    if (source[0] == '\0') {
        term_prompt(false);
        return;
    }
    busy = waiting = true;
}
bool repl_busy(void) {
    return busy || reset;
}
static atomic_bool halt;  // Ctrl-C was pressed: Python's own thread throws, its exception belongs to it
static atomic_bool thinking, slow;  // between lines: badger.think or a critter runs; it ran too long
static uint32_t    since;
static void heed(void) {
    if (atomic_load_explicit(&halt, memory_order_relaxed) && atomic_exchange(&halt, false)) mp_sched_keyboard_interrupt();
}
void repl_pending(void) {
    heed();
    mp_handle_pending(true);
}
void repl_interrupt(void) {
    if (thinking) halt = true;  // his brain or a critter, between lines
    if (busy) {
        halt = true;
    } else if (term_ready()) {
        source[0] = '\0';
        term_write("\n", 1);
        term_prompt(false);
    }
}
void repl_reset(void) {
    if (busy) halt = true;
    reset = true;
}
// Now and then while Python runs: a loop without end must leave time for others
#define THINK_MS 200  // for badger.think or a critter's step: longer is a loop without end
void repl_vm_hook(void) {
    static unsigned n;
    if (thinking && !slow && plat_ms() - since > THINK_MS) {
        slow = true;
        mp_sched_keyboard_interrupt();
    }
    heed();
    if ((++n & 0x3fff) == 0) plat_sleep_ms(1);
}

static char   aside[512];  // what they print between lines: it goes above the line being typed
static size_t aside_n;
void mp_hal_stdout_tx_strn_cooked(const char* str, size_t len) {
    plat_log(str, len);
    if (thinking) {
        for (size_t i = 0; i < len && aside_n < sizeof(aside); i++) aside[aside_n++] = str[i];
        return;
    }
    plat_lock();
    term_write(str, len);
    plat_unlock();
}
void gc_collect(void) {
    gc_collect_start();
    gc_helper_collect_regs_and_stack();
    gc_collect_end();
}
void nlr_jump_fail(void* val) {
    (void)val;
    for (;;) plat_sleep_ms(1000);
}

// ---- Errors as physics (src/fault.c): 1/0 a black hole, too deep a pit, Ctrl-C
// startles him, the rest falls down as its last line. Not in the film
static char   last_line[TERM_W];
static size_t last_n;
static void   keep(void* data, const char* str, size_t len) {
    (void)data;
    for (size_t i = 0; i < len && last_n < sizeof(last_line); i++) last_line[last_n++] = str[i] == '\n' ? ' ' : str[i];
}
static void physics(mp_obj_t exc) {
    const mp_obj_type_t* type  = mp_obj_get_type(exc);
    const mp_print_t     print = {NULL, keep};
    last_n                     = 0;
    mp_obj_print_helper(&print, exc, PRINT_EXC);
    plat_lock();
    if (!demo_film() && !demo_hers()) {
        if (mp_obj_is_subclass_fast(MP_OBJ_FROM_PTR(type), MP_OBJ_FROM_PTR(&mp_type_ZeroDivisionError))) fault_hole();
        else if (mp_obj_is_subclass_fast(MP_OBJ_FROM_PTR(type), MP_OBJ_FROM_PTR(&mp_type_KeyboardInterrupt))) fault_startle();
        else if (type == &mp_type_RuntimeError && last_n > 30 && memcmp(last_line + last_n - 14, "depth exceeded", 14) == 0) fault_pit();
        else fault_letters(last_line, last_n);
    }
    plat_unlock();
}

static void run(void) {
    nlr_buf_t nlr;
    if (nlr_push(&nlr) == 0) {
        mp_lexer_t*     lex  = mp_lexer_new_from_str_len(MP_QSTR__lt_stdin_gt_, source, strlen(source), 0);
        const qstr      name = lex->source_name;
        mp_parse_tree_t tree = mp_parse(lex, MP_PARSE_SINGLE_INPUT);
        mp_call_function_0(mp_compile(&tree, name, true));
        repl_pending();
        nlr_pop();
    } else {
        halt = false;
        mp_handle_pending(false);
        sound_event(SOUND_ERROR);
        mp_obj_print_exception(&mp_plat_print, (mp_obj_t)nlr.ret_val);
        physics((mp_obj_t)nlr.ret_val);
    }
}
// ---- Between lines: his brain (badger.think, modbadger.c) and the critters
// (world.spawn, modworld.c), when the world asks for them. Ctrl-C and too long stop
// them as an error; what they print goes above the line being typed
void modbadger_think(void);
void modworld_critters(void);
void modbadger_reset(void);
void modworld_reset(void);
bool repl_thinks(void) {
    return thinking;
}
void repl_think(void) {
    since = plat_ms();
}
void repl_fumble(void* exc, const char* who) {
    halt = false;
    mp_handle_pending(false);
    sound_event(SOUND_ERROR);
    if (slow) mp_printf(&mp_plat_print, "%s: longer than %d ms, a loop without end?\n", who, THINK_MS);
    else mp_obj_print_exception(&mp_plat_print, (mp_obj_t)exc);
    slow = false;
}
static void between(void) {
    plat_lock();
    const bool due = badger_asks() || critters_asking();
    plat_unlock();
    if (!due) return;
    aside_n  = 0;
    thinking = true;
    modbadger_think();
    modworld_critters();
    thinking = false;
    halt = slow = false;
    if (aside_n == 0) return;
    plat_lock();
    term_aside(aside, aside_n);
    plat_unlock();
}
bool repl_owes(void) {
    plat_lock();
    const bool is = badger_asks() || critters_asking();
    plat_unlock();
    return is || thinking;
}

static mp_obj_t leave(size_t n, const mp_obj_t* a) {  // exit(1) too
    (void)n, (void)a;
    if (!asked) {
        asked = true;
        mp_printf(&mp_plat_print, "he is still digging! exit() again, if you mean it\n");
        return mp_const_none;
    }
    plat_exit();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(leave_obj, 0, 1, leave);

extern const mp_obj_type_t badger_type;  // src/py/modbadger.c
extern const mp_obj_fun_builtin_var_t help_obj;  // src/py/modeggs.c

static void one_python(char* heap, void* top) {
    mp_stack_set_top(top);
    mp_stack_set_limit(STACK - 4096);
    gc_init(heap, heap + HEAP);
    mp_init();
    mp_store_global(MP_QSTR_exit, MP_OBJ_FROM_PTR(&leave_obj));
    mp_store_global(MP_QSTR_quit, MP_OBJ_FROM_PTR(&leave_obj));
    mp_store_global(MP_QSTR_help, MP_OBJ_FROM_PTR(&help_obj));
    mp_store_global(MP_QSTR_Badger, MP_OBJ_FROM_PTR(&badger_type));
    modbadger_reset();
    modworld_reset();
    plat_lock();
    source[0] = '\0';
    repl_heal();
    asked = false;
    grains_clear();  // again: the last line may have waited for the lock
    demo_tilt(false);
    show_reset();
    demo_look(0);
    space_reset();
    finale_reset();
    snake_reset();
    badger_reset();
    wake_reset();
    play_reset();
    score_reset();
    sound_reset();
    fun_reset();
    badger_minded(false);
    critters_reset();
    fault_reset();
    term_clear();
    term_prompt(false);
    reset = waiting = busy = false;
    plat_unlock();
    while (!reset) {
        if (!waiting) {
            between();
            plat_sleep_ms(2);
            continue;
        }
        waiting         = false;
        const bool more = mp_repl_continue_with_input(source);
        if (!more) {
            run();
            source[0] = '\0';
        }
        const bool snake = mp_map_lookup(&mp_globals_get()->map, MP_OBJ_NEW_QSTR(MP_QSTR_snake), MP_MAP_LOOKUP) != NULL;
        plat_lock();
        snake_imported(snake);
        term_prompt(more);
        busy = false;
        plat_unlock();
    }
    mp_deinit();
}
static void thread(void) {
    char* heap = plat_alloc(HEAP);
    int   top;
    for (;;) one_python(heap, &top);
}
void repl_start(void) {
    reset = true;
    plat_thread(thread, STACK);
}
