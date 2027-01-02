#!/usr/bin/env bash
# Export WebGPU captures made by the two backflip tests.
set -euo pipefail
cd "$(dirname "$0")/.."
captures=out/gate/skybreak
game=games/skybreak
still() {
  magick "$captures/$1-webgpu.png" -sampling-factor 4:4:4 -quality 95 "$game/art/$2.jpg"
}
still flight-jump-1 flip-city
still flight-jump-4 flip-ridge
still flight-ghost flip-ghost
still flip-inverted flip-release
still flip-pump flip-pump
still flip-guide guide
if [[ ${1:-} != --stills ]]; then
  mkdir -p "out/skybreak-preview"
  ffmpeg -nostdin -loglevel error -y -i "$captures/flight-line-webgpu.mp4" \
    -c:v libx264 -crf 20 -maxrate 28M -bufsize 28M -preset medium -threads 6 \
    -pix_fmt yuv420p -c:a copy -movflags +faststart "out/skybreak-preview/backflip.mp4"
fi
