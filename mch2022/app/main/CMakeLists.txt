# SPDX-FileCopyrightText: 2024 Nicolai Electronics
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: CC0-1.0
idf_component_register(
	SRCS "main.c" "fpga.c" "../../common/story.c" "../../common/send.c" "../../../src/grains.c" "../../../src/badger.c" "../../../src/line.c"
	INCLUDE_DIRS "." "../../common" "../../../src" "../../../micropython"
	EMBED_FILES "ground.bin"  # made by `make bitstream` in the folder above
	PRIV_REQUIRES badge-bsp esp_driver_gpio esp_driver_spi esp_timer
)
target_compile_options(${COMPONENT_LIB} PRIVATE -O2 -Wall -Wextra -DOWN_GROUND -ffp-contract=off)
