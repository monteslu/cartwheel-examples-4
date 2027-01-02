#!/usr/bin/env bash
# Use skybreak-routes.mjs webgpu, plus skybreak-play.mjs webgpu --attract.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p out/skybreak-preview
src=out/gate/skybreak
art=games/skybreak/art
photo() {
  magick "$src/$1-webgpu.png" -sampling-factor 4:4:4 -quality 95 "$art/$2.jpg"
}
photo route-title launch
photo route-flow flow-menu
photo route-freeride style-menu
photo route-race routes
photo route-cup four-riders
photo route-guide guide
photo demo demo
if [[ ${1:-} != --photos ]]; then
  ffmpeg -nostdin -loglevel error -y -i "$src/attract-webgpu.mp4" \
    -c:v libx264 -crf 22 -preset fast -threads 5 -pix_fmt yuv420p -c:a copy -movflags +faststart \
    out/skybreak-preview/attract.mp4
fi
