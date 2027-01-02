#!/usr/bin/env bash
# Run tests/skybreak-manual.mjs webgpu --video before refreshing the gallery.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p out/skybreak-preview
src=out/gate/skybreak
magick "$src/manual-webgpu.png" -sampling-factor 4:4:4 -quality 95 games/skybreak/art/manual.jpg
ffmpeg -nostdin -loglevel error -y -i "$src/manual-webgpu.mp4" -c:v libx264 -crf 22 -preset fast \
  -threads 4 -pix_fmt yuv420p -c:a copy -movflags +faststart out/skybreak-preview/manual.mp4
