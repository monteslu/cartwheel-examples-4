#!/usr/bin/env bash
# Use uncompressed romdev frames for the launcher and the same inputs for the film.
set -euo pipefail
cd "$(dirname "$0")/.."
src=out/gate/skybreak
dst=games/skybreak
shot() {
  magick "$src/trail-plunge-helmet-$1-webgpu.png" -sampling-factor 4:4:4 -quality 95 "$dst/art/plunge-$2.jpg"
}
shot 4810 takeoff
shot 4967 station
shot 5235 face
mkdir -p "out/skybreak-preview"
ffmpeg -nostdin -loglevel error -y -i "$src/trail-plunge-helmet-webgpu.mp4" \
  -c:v libx264 -crf 21 -maxrate 25M -bufsize 28M -preset medium -threads 6 \
  -pix_fmt yuv420p -c:a copy -movflags +faststart "out/skybreak-preview/plunge.mp4"
