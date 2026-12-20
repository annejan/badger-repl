# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
idf_component_register(
    SRCS main.c ink.c lamps.c touch.c ../part/part.c ../part/pen.c ../part/wave.c ../part/words.c ../part/flow.c ../part/burrow.c ../../src/badger.c ../../src/grains.c ../../src/line.c
    INCLUDE_DIRS . ../part ../../src
    PRIV_REQUIRES esp_driver_gpio esp_driver_spi esp_driver_i2c esp_driver_uart esp_timer nvs_flash)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -O2 -DOWN_GROUND)
