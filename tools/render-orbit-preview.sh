#!/bin/sh
# Host test renderer only. Original synthetic backdrop; no music or audio track.
set -eu
if [ "$#" -ne 3 ]; then echo 'Usage: render-orbit-preview.sh TEST_BINARY SYNTHETIC_BACKDROP OUTPUT.mp4' >&2; exit 2; fi
TEST="$1"; BACK="$2"; OUT="$3"
export TG_UI_FONTS="$(realpath assets)"
"$TEST" --preview | ffmpeg -hide_banner -loglevel error -y -loop 1 -framerate 30 -i "$BACK" -f rawvideo -pixel_format bgra -video_size 1920x1080 -framerate 30 -i pipe:0 -filter_complex '[0:v]scale=1920:1080,setsar=1,format=rgba[bg];[bg][1:v]overlay=shortest=1:format=auto,setsar=1,format=yuv420p[out]' -map '[out]' -an -c:v libx264 -crf 18 -preset fast -r 30 -t 5.8 -movflags +faststart "$OUT"
