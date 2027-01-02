#!/usr/bin/env bash
# The same tilt and camera inputs as the two interactive tests. All
# stills are complete frames. The replay is part of the ride.
set -euo pipefail
cd "$(dirname "$0")/.."
dst=games/skybreak
frame() {
  magick "out/skybreak-$1.png" -sampling-factor 4:4:4 -quality 95 "$dst/art/helmet-$2.jpg"
}
# node tests/skybreak-notches.mjs webgpu --spot=20 --ride-along --clean
frame notches/late-20-ride-clean-320-webgpu saddle
frame notches/late-20-ride-clean-361-webgpu invert
frame notches/late-20-ride-clean-388-webgpu catch
# node tests/skybreak-bigair.mjs webgpu --spot=18 --flip --ride-along --midday --clean
frame diamond/noon-flip-18-ride-clean-245-webgpu plunge
frame diamond/noon-flip-18-ride-clean-lock-webgpu guide
# node tests/skybreak-notches.mjs gl --spot=20 --ride-along --clean --video
src=out/skybreak-notches/late-20-ride-clean-gl.mp4
if [[ -f "$src" && "${1:-}" != --stills ]]; then
  mkdir -p "out/skybreak-preview"
  ffmpeg -nostdin -loglevel error -y -threads 4 -i "$src" \
    -c:v libx264 -crf 16 -maxrate 23800k -bufsize 27700k -preset medium -threads 6 \
    -pix_fmt yuv420p -c:a copy -movflags +faststart "out/skybreak-preview/ride-along.mp4"
fi
