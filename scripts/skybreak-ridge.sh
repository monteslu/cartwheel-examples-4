#!/usr/bin/env bash
# Run tests/skybreak-ridge.mjs webgpu with and without --video.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p out/skybreak-preview
src=out/gate/skybreak
for frame in 55 108 152 179 195 232; do
  magick "$src/ridge-$frame-webgpu.png" -sampling-factor 4:4:4 -quality 95 "games/skybreak/art/ridge-$frame.jpg"
done
ffmpeg -nostdin -loglevel error -y -i "$src/ridge-webgpu.mp4" -c:v libx264 -crf 25 -preset fast \
  -threads 5 -pix_fmt yuv420p -c:a copy -movflags +faststart out/skybreak-preview/vertigo.mp4
