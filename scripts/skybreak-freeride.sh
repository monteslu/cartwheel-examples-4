#!/usr/bin/env bash
# From the romdev --video --finish capture.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p out/skybreak-preview
src=out/gate/skybreak
for frame in carve style-landing style-menu style-finish; do
  magick "$src/$frame-webgpu.png" -sampling-factor 4:4:4 -quality 95 "games/skybreak/art/$frame.jpg"
done
ffmpeg -nostdin -loglevel error -y -i "$src/style-webgpu.mp4" -c:v libx264 -crf 22 -preset fast \
  -threads 4 -pix_fmt yuv420p -c:a copy -movflags +faststart out/skybreak-preview/freeride.mp4
