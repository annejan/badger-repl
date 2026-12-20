#!/bin/bash
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# All four badges together on this PC, each its own program with its real code, joined by
# pipes that carry what the wires will: tools/all.sh SECONDS FOLDER [WITHOUT: mch, sha, star]...
# STAR_HELLO="SECOND HUE ...": visitors' stars. In FOLDER: raw pictures, lights and sound.
set -e
cd "$(dirname "$0")/.."
seconds=$1 to=$2; shift 2
mkdir -p "$to"
make -s -C desktop && make -s -C mch2022 film && make -s -C sha2017 sim/sim && make -s -C starfish sim
trap '' PIPE  # who is told that the others are gone still closes its files
pipes=$(mktemp -d); trap 'rm -rf "$pipes"' EXIT
all=()
for b in mch sha star; do
    [[ " $* " == *" $b "* ]] && continue
    mkfifo "$pipes/$b.to" "$pipes/$b.from"; all+=("$pipes/$b.to" "$pipes/$b.from")
    case $b in
        mch) mch2022/build/film 99999999 --raw "$to/mch.raw" --sound "$to/mch.s16" --bus "$pipes/mch.to" "$pipes/mch.from" "$to/mch.lights" > "$to/mch.log" & ;;
        sha) sha2017/sim/sim --bus "$pipes/sha.to" "$pipes/sha.from" "$to/sha.ink" "$to/sha.lights" "$to/sha.s16" > "$to/sha.log" & ;;
        star) starfish/build/sim "$pipes/star.to" "$pipes/star.from" "$to/star.lights" $STAR_HELLO > "$to/star.log" & ;;
    esac
done
desktop/badger --bus "$seconds" "$to/tan.raw" "$to/tan.s16" "${all[@]}" > "$to/tan.log"
wait
