#!/usr/bin/env bash
# These are full frames from the same ride with two camera choices.
set -euo pipefail
cd "$(dirname "$0")/.."
src=out/gate/skybreak
dst=games/skybreak
shot() {
  magick "$src/trail-whip-$1-webgpu.png" -sampling-factor 4:4:4 -quality 95 "$dst/art/crest-$2.jpg"
}
shot helmet-178 hollow
shot helmet-449 moon
shot helmet-487 bars
shot shoulder-466 lift
shot shoulder-494 whip
shot helmet-516 drop
shot shoulder-548 catch
shot helmet-624 line
mkdir -p "out/skybreak-preview"
ffmpeg -nostdin -loglevel error -y -i "$src/trail-whip-helmet-webgpu.mp4" \
  -c:v libx264 -crf 21 -maxrate 26M -bufsize 28M -preset medium -threads 6 \
  -pix_fmt yuv420p -c:a copy -movflags +faststart "out/skybreak-preview/crest.mp4"
