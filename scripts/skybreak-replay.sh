#!/usr/bin/env bash
# Capture with tests/skybreak-replay.mjs webgpu --video.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p out/skybreak-preview
src=out/gate/skybreak
for name in review-air telephoto review-end; do
  magick "$src/$name-webgpu.png" -sampling-factor 4:4:4 -quality 95 "games/skybreak/art/$name.jpg"
done
ffmpeg -nostdin -loglevel error -y -i "$src/orbit-webgpu.mp4" -c:v libx264 -crf 21 -preset fast \
  -threads 4 -pix_fmt yuv420p -c:a copy -movflags +faststart out/skybreak-preview/orbit.mp4
