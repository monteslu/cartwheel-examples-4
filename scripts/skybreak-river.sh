#!/usr/bin/env bash
# From skybreak-cup.mjs webgpu --river, then --crown --line --clean
# in both Helmet and Chase views. Keep the whole first-person run.
set -euo pipefail
cd "$(dirname "$0")/.."
src=out/gate/skybreak
dst=games/skybreak
shot() {
  magick "$src/field-6-$1-webgpu.png" -sampling-factor 4:4:4 -quality 95 "$dst/art/river-$2.jpg"
}
shot helmet-84 hollow
shot helmet-158 flight
shot helmet-187 park
shot helmet-239 bend
shot chase-203 dive
shot chase-74 pass
mkdir -p "out/skybreak-preview"
ffmpeg -nostdin -loglevel error -y -i "$src/river-webgpu.mp4" \
  -c:v libx264 -crf 21 -maxrate 26M -bufsize 28M -preset medium -threads 6 \
  -pix_fmt yuv420p -c:a copy -movflags +faststart "out/skybreak-preview/river.mp4"
