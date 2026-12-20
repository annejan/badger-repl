#!/bin/sh
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
# The whole story as an mp4 that a phone plays, under 20 MB:
# tools/video.sh out.mp4 [arguments for sim/sim]
set -e
[ $# -ge 1 ] || { echo "usage: $0 out.mp4 [arguments for sim/sim]" >&2; exit 1; }
out=$1; shift
here=$(dirname "$0")/..
dir=$(mktemp -d)
trap 'rm -r "$dir"' EXIT
"$here/sim/sim" --video - --sound "$dir/hum" "$@" |
    ffmpeg -v error -y -f rawvideo -pix_fmt rgb24 -s 1280x720 -r 50 -i - -c:v libx264 -preset fast -tune animation -crf 20 \
        -maxrate 1500k -bufsize 3000k -pix_fmt yuv420p -threads 6 "$dir/picture.mp4"
ffmpeg -v error -y -i "$dir/picture.mp4" -f s16le -ar 48000 -ac 1 -i "$dir/hum" -c:v copy -c:a aac -b:a 96k -ac 2 -movflags +faststart "$out"
