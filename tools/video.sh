#!/bin/sh
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
# The film as an mp4 that a phone plays and Discord takes (under 20 MB):
# tools/video.sh SECONDS out.mp4 [FROM]
# RUN=lines.txt tools/video.sh ...: the lines of that file instead (desktop/badger --run),
# then SECONDS more
set -e
[ $# -ge 2 ] || { echo "usage: $0 SECONDS out.mp4 [FROM]" >&2; exit 1; }
from=${3:-0}
dir=$(mktemp -d)
trap 'rm -r "$dir"' EXIT
if [ -n "$RUN" ]; then
    "$(dirname "$0")/../desktop/badger" --run "$RUN" --video "$1" "$dir/v" "$dir/a" > /dev/null
    set -- "$(($(wc -c < "$dir/a") / 192000))" "$2" "$from" # all of it, in seconds
else
    "$(dirname "$0")/../desktop/badger" --video "$1" "$dir/v" "$dir/a" > /dev/null
fi
rate=$((18000 * 8 / ($1 - from) - 128)) # kbit/s: 18 MB with the sound
[ $rate -lt 4000 ] || rate=4000
code() { # PASS, then what to do with the result
    pass=$1; shift
    ffmpeg -v error -y -f rawvideo -pix_fmt rgb565le -s 400x240 -r 30 -ss "$from" -i "$dir/v" \
        -f s16le -ar 48000 -ac 2 -ss "$from" -i "$dir/a" -vf scale=1200:720:flags=neighbor -c:v libx264 -preset fast \
        -b:v ${rate}k -pass "$pass" -passlogfile "$dir/log" -pix_fmt yuv420p -threads 6 "$@"
}
code 1 -an -f null /dev/null
code 2 -c:a aac -b:a 128k -shortest -movflags +faststart "$2"
