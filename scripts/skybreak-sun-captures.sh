#!/usr/bin/env bash
# Each full frame comes from the running cart at 1920x1080.
set -euo pipefail
cd "$(dirname "$0")/.."
dst=games/skybreak
shot() {
  magick "out/skybreak-$1.png" -sampling-factor 4:4:4 -quality 95 "$dst/art/sun-$2.jpg"
}
shot bigair/18-helmet-clean-225-webgpu lift
shot bigair/22-chase-clean-261-gl meadow
shot bigair/22-chase-clean-side162-gl flight
shot bigair/24-shoulder-clean-124-webgpu bend
shot bigair/24-shoulder-clean-368-webgpu air
shot bigair/19-helmet-clean-326-webgpu skyline
shot ridgewalk/gravel-webgpu tread
shot eagle/clean-helmet-453-gl eagle
shot eagle/clean-chase-487-webgpu descent
shot eagle/clean-chase-555-webgpu drop

src=out/skybreak-eagle/clean-helmet-webgpu.mp4
if [[ -f $src ]]; then
  mkdir -p "out/skybreak-preview"
  ffmpeg -nostdin -loglevel error -y -i "$src" \
    -c:v libx264 -crf 19 -maxrate 14000k -bufsize 17900k -preset medium -threads 6 \
    -pix_fmt yuv420p -c:a copy -movflags +faststart "out/skybreak-preview/sundown.mp4"
fi
