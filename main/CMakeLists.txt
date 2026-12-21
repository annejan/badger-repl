# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: CC0-1.0
set(root ${CMAKE_CURRENT_LIST_DIR}/..)
file(GLOB own ${root}/src/*.c ${root}/src/py/*.c)
if(NOT CMAKE_BUILD_EARLY_EXPANSION)
	# MicroPython's sources with the names of our modules in them
	file(GLOB py ${root}/src/py/*)
	set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${py} ${own})
	execute_process(COMMAND env -u MAKEFLAGS -u MAKELEVEL make -C ${root}/desktop micropython_embed/made
		COMMAND_ERROR_IS_FATAL ANY OUTPUT_QUIET)
endif()
set(embed ${root}/desktop/micropython_embed)
file(GLOB mp ${embed}/py/*.c ${embed}/shared/runtime/*.c)
idf_component_register(
	SRCS
		"main.c"
		${own}
		${mp}
	PRIV_REQUIRES
		esp_app_format
		esp_driver_ppa
		esp_driver_gpio
		esp_driver_uart
		esp_timer
		fatfs
		nvs_flash
		badge-bsp
		tpk_badge_hid
		tpk_display
		tpk_audio
		tpk_audio_ring
		tpk_sdlog
		tpk_crashlog
		tpk_profiler
	INCLUDE_DIRS
		"."
		"../src"
		"../src/py"
		"../desktop"
		"${embed}"
		"${embed}/port"
		"../micropython"
)
set_source_files_properties(${root}/src/grains.c ${root}/src/space.c PROPERTIES COMPILE_OPTIONS "-O3")
set_source_files_properties(${mp} PROPERTIES COMPILE_OPTIONS "-w")
