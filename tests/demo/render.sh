#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Requires a C++17 compiler, Cairo with pkg-config and full FFmpeg with libx264.
set -euo pipefail
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
c++ -O3 -std=c++17 "$(dirname "$0")/sunset.cpp" $(pkg-config --cflags --libs cairo) -o "$tmp/render"
"$tmp/render" | ffmpeg -v error -f rawvideo -pix_fmt bgra -s 1280x720 -r 30 -i - \
  -f lavfi -i "aevalsrc=0.026*(sin(2*PI*196*t)+sin(2*PI*293.66*t)+sin(2*PI*392*t))*(0.48-0.44*cos(PI*t/3))+0.08*sin(2*PI*880*t)*between(t\\,10\\,10.1):s=48000:d=30" \
  -c:v libx264 -pix_fmt yuv420p -preset veryfast -crf 17 -movflags +faststart \
  -c:a aac -b:a 96k -y "${1:-Sunset.mp4}"
