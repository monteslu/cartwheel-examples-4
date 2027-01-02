#!/usr/bin/env bash
# Native 1920 x 1080 captures from the same pad runs as the challenge tests.
set -euo pipefail
cd "$(dirname "$0")/.."
src=out/skybreak-bigair
dst=games/skybreak
shot() {
  magick "$src/$1.png" -sampling-factor 4:4:4 -quality 95 "$dst/art/bigair-$2.jpg"
}
shot 18-helmet-clean-235-webgpu plunge
shot 22-chase-clean-304-gl viaduct
shot 24-shoulder-clean-368-gl river
shot 6-helmet-clean-245-webgpu needle
shot 22-chase-clean-side162-gl flight
shot 18-tour-board-gl spots
shot 18-tour-225-gl cue
shot 18-tour-side174-gl gold
if [[ -f $src/18-tour-webgpu.mp4 ]]; then
  mkdir -p "out/skybreak-preview"
  ffmpeg -nostdin -loglevel error -y -i "$src/18-tour-webgpu.mp4" \
    -c:v libx264 -crf 19 -maxrate 14000k -bufsize 17900k -preset medium -threads 6 \
    -pix_fmt yuv420p -c:a copy -movflags +faststart "out/skybreak-preview/bigair.mp4"
fi
