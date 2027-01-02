#!/usr/bin/env bash
# Use the matching romdev runs of skybreak-flow.mjs with no flag, --video and --finish.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p out/skybreak-preview
src=out/gate/skybreak
for name in menu aim first streak finish; do
  magick "$src/flow-$name-webgpu.png" -sampling-factor 4:4:4 -quality 95 "games/skybreak/art/flow-$name.jpg"
done
ffmpeg -nostdin -loglevel error -y -i "$src/flow-webgpu.mp4" -c:v libx264 -crf 22 -preset fast \
  -threads 4 -pix_fmt yuv420p -c:a copy -movflags +faststart out/skybreak-preview/flow.mp4
