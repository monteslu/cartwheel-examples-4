#!/usr/bin/env bash
# All five angles come straight from the game's 1080p output.
set -euo pipefail
cd "$(dirname "$0")/.."
src=out/skybreak-valley
dst=games/skybreak
shot() {
  magick "$src/trail-$1-helmet-$2-webgpu.png" -sampling-factor 4:4:4 -quality 95 "$dst/art/outlook-$3.jpg"
}
shot rail 5286 drop
shot outlook 5431 trains
shot depot 5654 hall
shot orbit 700 moon
shot orbit 908 orbit
mkdir -p "out/skybreak-preview"
ffmpeg -nostdin -loglevel error -y -i "$src/trail-rail-helmet-webgpu.mp4" \
  -c:v libx264 -crf 21 -maxrate 25M -bufsize 28M -preset medium -threads 6 \
  -pix_fmt yuv420p -c:a copy -movflags +faststart "out/skybreak-preview/outlook.mp4"
