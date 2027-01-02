#!/usr/bin/env bash
# Use uncompressed romdev frames for the launcher and the same inputs for the film.
set -euo pipefail
cd "$(dirname "$0")/.."
src=out/gate/skybreak
dst=games/skybreak
shot() {
  magick "$src/trail-grove-helmet-$1-webgpu.png" -sampling-factor 4:4:4 -quality 95 "$dst/art/grove-$2.jpg"
}
shot 2731 ridge
shot 3241 air
shot 2855 turn
for view in up0-orbit up1-shoulder; do
  magick "$src/trail-helmet-${view%-*}-webgpu.png" -sampling-factor 4:4:4 -quality 95 "$dst/art/grove-${view#*-}.jpg"
done
mkdir -p "out/skybreak-preview"
ffmpeg -nostdin -loglevel error -y -i "$src/trail-grove-helmet-webgpu.mp4" \
  -c:v libx264 -crf 21 -maxrate 25M -bufsize 28M -preset medium -threads 6 \
  -pix_fmt yuv420p -c:a copy -movflags +faststart "out/skybreak-preview/grove.mp4"
