# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: CC0-1.0
idf_component_register(
	SRCS
		"main.c"
		"../src/grains.c"
	PRIV_REQUIRES
		esp_app_format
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
)
set_source_files_properties("../src/grains.c" PROPERTIES COMPILE_OPTIONS "-O3")
