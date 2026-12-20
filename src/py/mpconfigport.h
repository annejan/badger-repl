// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// MicroPython, the same on the desktop and on the badge

#include <port/mpconfigport_common.h>

#define MICROPY_CONFIG_ROM_LEVEL  (MICROPY_CONFIG_ROM_LEVEL_CORE_FEATURES)
#define MICROPY_ENABLE_COMPILER   (1)
#define MICROPY_ENABLE_GC         (1)
#define MICROPY_PY_GC             (1)
#define MICROPY_MODULE_BUILTIN_INIT (1)  // import this
#define MICROPY_MODULE_ATTR_DELEGATION (1)  // world.score = 9999
#define MICROPY_FLOAT_IMPL        (MICROPY_FLOAT_IMPL_FLOAT)
#define MICROPY_PY_SYS_PLATFORM   "badger"
#define MICROPY_HELPER_REPL       (1)
#define MICROPY_KBD_EXCEPTION     (1)
#define MICROPY_STACK_CHECK       (1)
#define MICROPY_ERROR_REPORTING   (MICROPY_ERROR_REPORTING_DETAILED)
#define MICROPY_ENABLE_SOURCE_LINE (1)
// no files: import finds only what is built in
#define MICROPY_ENABLE_EXTERNAL_IMPORT (0)
#define MICROPY_PY_IO                  (0)
#define MICROPY_PY_RANDOM              (0)
#define MICROPY_PY_TIME                (0)
#define MICROPY_PY_MICROPYTHON         (0)

extern void repl_vm_hook(void);
#define MICROPY_VM_HOOK_LOOP repl_vm_hook();
