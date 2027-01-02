#!/usr/bin/env bash
# Export complete romdev frames and the ride from the start to the river.
set -euo pipefail
cd "$(dirname "$0")/.."
src=out/gate/skybreak
dst=games/skybreak
shot() {
  magick "$src/trail-$1-webgpu.png" -sampling-factor 4:4:4 -quality 95 "$dst/art/waterfront-$2.jpg"
}
shot quays-helmet-494 takeoff
shot quays-helmet-516 river
shot quays-helmet-438 sky
shot quays-helmet-665 drop
shot crossing-helmet-2471 spur
magick "$src/trail-quays-shoulder-665-webgpu.png" -sampling-factor 4:4:4 -quality 95 "$dst/art/shoulder.jpg"
mkdir -p "out/skybreak-preview"
ffmpeg -nostdin -loglevel error -y -i "$src/trail-quays-helmet-webgpu.mp4" \
  -c:v libx264 -crf 21 -maxrate 26M -bufsize 28M -preset medium -threads 6 \
  -pix_fmt yuv420p -c:a copy -movflags +faststart "out/skybreak-preview/waterfront.mp4"
