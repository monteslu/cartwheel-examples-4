#!/bin/bash
# Export the gallery and the continuous camera run from romdev.
set -euo pipefail
cd "$(dirname "$0")/.."
src=out/skybreak-slide
dst=games/skybreak
shot() {
  magick "$src/$1.png" -sampling-factor 4:4:4 -quality 95 "$dst/art/slide-$2.jpg"
}
shot clean-shoulder-874-webgpu edge
shot clean-shoulder-968-webgpu bank
shot clean-chase-598-webgpu fall
shot hud-shoulder-1032-gl record
shot clean-tour-1288-webgpu air
mkdir -p "out/skybreak-preview"
ffmpeg -nostdin -loglevel error -y -i "$src/clean-tour-webgpu.mp4" \
  -c:v libx264 -crf 20 -maxrate 25M -bufsize 28M -preset medium -threads 6 \
  -pix_fmt yuv420p -c:a copy -movflags +faststart "out/skybreak-preview/slide.mp4"
