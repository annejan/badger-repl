# SPDX-FileCopyrightText: 2024 Nicolai Electronics
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: CC0-1.0
# The app for the MCH2022 badge. It only builds: there is no target that writes to a
# badge on purpose, see "The first time on the badge" in ../README.md.
DEVICE         ?= mch2022
IDF_VERSION    ?= v6.0.2
BUILD          ?= build/$(DEVICE)
IDF_PATH       ?= $(shell cat .IDF_PATH 2>/dev/null || cat ../../.IDF_PATH 2>/dev/null || echo '$(HOME)/.espressif/$(IDF_VERSION)/esp-idf')
IDF_TOOLS_PATH ?= $(shell cat .IDF_TOOLS_PATH 2>/dev/null || echo '$(HOME)/.espressif/tools')
IDF_PARAMS     := -B $(BUILD) -DSDKCONFIG_DEFAULTS=sdkconfigs/$(DEVICE) -DSDKCONFIG=sdkconfig_$(DEVICE) -DIDF_TARGET=esp32
SHELL          := /usr/bin/env bash
ifneq ($(DEVICE),mch2022)
$(error this app is for the MCH2022 badge only)
endif
export IDF_PATH IDF_TOOLS_PATH
export IDF_GITHUB_ASSETS ?= dl.espressif.com/github_assets

.PHONY: build size clean
build:
	source "$(IDF_PATH)/export.sh" >/dev/null && idf.py $(IDF_PARAMS) build
size:
	source "$(IDF_PATH)/export.sh" >/dev/null && idf.py $(IDF_PARAMS) size
clean:
	rm -rf build sdkconfig_$(DEVICE) managed_components
