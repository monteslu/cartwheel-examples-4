#!/bin/bash
# Export the 18 second route with three camera changes from romdev.
set -euo pipefail
cd "$(dirname "$0")/.."
src=out/skybreak-skyline
dst=games/skybreak
shot() {
  magick "$src/$1.png" -sampling-factor 4:4:4 -quality 95 "$dst/art/skyline-$2.jpg"
}
shot clean-tour-443-webgpu lip
shot clean-tour-531-webgpu turn
shot clean-tour-1246-webgpu bars
shot hud-shoulder-593-gl manual
shot hud-shoulder-866-gl bank
mkdir -p "out/skybreak-preview"
ffmpeg -nostdin -loglevel error -y -i "$src/clean-tour-webgpu.mp4" \
  -c:v libx264 -crf 20 -maxrate 21100k -bufsize 26500k -preset medium -threads 6 \
  -pix_fmt yuv420p -c:a copy -movflags +faststart "out/skybreak-preview/skyline.mp4"
