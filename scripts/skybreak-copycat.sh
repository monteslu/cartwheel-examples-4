#!/usr/bin/env bash
# Export the WebGPU ride made by skybreak-copycat.mjs and its --clip pass.
set -euo pipefail
cd "$(dirname "$0")/.."
src=out/gate/skybreak
game=games/skybreak
for name in menu leader match whip flip finish; do
  magick "$src/copy-$name-webgpu.png" -sampling-factor 4:4:4 -quality 95 "$game/art/copy-$name.jpg"
done
if [[ ${1:-} != --stills ]]; then
  mkdir -p "out/skybreak-preview"
  ffmpeg -nostdin -loglevel error -y -i "$src/copy-run-webgpu.mp4" \
    -c:v libx264 -crf 20 -maxrate 27M -bufsize 27M -preset medium -threads 6 \
    -pix_fmt yuv420p -c:a copy -movflags +faststart "out/skybreak-preview/copycat.mp4"
fi
