#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p out/skybreak-preview
src=out/gate/skybreak
for name in whip-air whip-pump skid; do
  magick "$src/$name-webgpu.png" -sampling-factor 4:4:4 -quality 95 "games/skybreak/art/$name.jpg"
done
ffmpeg -nostdin -loglevel error -y -i "$src/whip-webgpu.mp4" -c:v libx264 -crf 22 -preset fast \
  -threads 4 -pix_fmt yuv420p -c:a copy -movflags +faststart out/skybreak-preview/whip.mp4
