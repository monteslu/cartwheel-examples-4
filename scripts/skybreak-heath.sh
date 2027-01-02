#!/usr/bin/env bash
# Full frames, unaltered camera field and chronological gameplay.
set -euo pipefail
cd "$(dirname "$0")/.."
src=out/skybreak-heath
dst=games/skybreak
shot() {
  magick "out/skybreak-$1.png" -sampling-factor 4:4:4 -quality 95 "$dst/art/heath-$2.jpg"
}
shot heath/tour-2460-webgpu flight
shot heath/helmet-look-2760-gl helmet
shot heath/tour-1850-webgpu ridge
shot heath/helmet-look-1865-gl spruce
shot trackside/pan-2460-guide-gl guide
shot trackside/pan-2460-2475-gl pan
if [[ -f $src/tour-webgpu.mp4 ]]; then
  mkdir -p "out/skybreak-preview"
  ffmpeg -nostdin -loglevel error -y -i "$src/tour-webgpu.mp4" \
    -c:v libx264 -crf 19 -maxrate 14000k -bufsize 17900k -preset medium -threads 6 \
    -pix_fmt yuv420p -c:a copy -movflags +faststart "out/skybreak-preview/heath.mp4"
fi
