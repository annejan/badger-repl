#!/bin/sh
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
# The film as an mp4 that a phone plays: tools/video.sh SECONDS out.mp4
set -e
[ $# -eq 2 ] || { echo "usage: $0 SECONDS out.mp4" >&2; exit 1; }
dir=$(mktemp -d)
trap 'rm -r "$dir"' EXIT
"$(dirname "$0")/../desktop/badger" --video "$1" "$dir/v" "$dir/a" > /dev/null
ffmpeg -v error -y -f rawvideo -pix_fmt rgb565le -s 400x240 -r 30 -i "$dir/v" -f s16le -ar 48000 -ac 2 -i "$dir/a" \
    -vf scale=1200:720:flags=neighbor -c:v libx264 -preset veryfast -crf 24 -pix_fmt yuv420p -threads 4 \
    -c:a aac -b:a 128k -shortest -movflags +faststart "$2"
