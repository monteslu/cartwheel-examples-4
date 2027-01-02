#!/usr/bin/env bash
# Use the full framebuffer for each view. The last two flips are a
# continuous stretch of the ride, including the live camera change.
set -euo pipefail
cd "$(dirname "$0")/.."
dst=games/skybreak
frame() {
  magick "out/skybreak-$1.png" -sampling-factor 4:4:4 -quality 95 "$dst/art/terraces-$2.jpg"
}
# node tests/skybreak-notches.mjs webgpu --spot=27 --shoulder --clean
frame notches/late-27-shoulder-clean-363-webgpu finish
frame notches/late-27-shoulder-clean-307-webgpu lip
frame notches/late-27-shoulder-clean-402-webgpu catch
# node tests/skybreak-notches.mjs gl --spot=25 --ride-along --midday --clean
frame notches/day-25-ride-clean-260-gl approach
# node tests/skybreak-ridgewalk.mjs webgpu --city --midday
# node tests/skybreak-ridgewalk.mjs gl --city
frame ridgewalk/noon-clock-webgpu quay
frame ridgewalk/noon-roofs-webgpu gardens
frame ridgewalk/city-market-gl market
# node tests/skybreak-seven.mjs gl --finale --clean --video
src=out/skybreak-seven/late-finale-clean-gl.mp4
if [[ -f "$src" && "${1:-}" != --stills ]]; then
  mkdir -p "out/skybreak-preview"
  ffmpeg -nostdin -loglevel error -y -threads 4 -ss 23 -i "$src" \
    -c:v libx264 -crf 16 -maxrate 15400k -bufsize 17400k -preset medium -threads 6 \
    -pix_fmt yuv420p -c:a aac -b:a 224k -movflags +faststart "out/skybreak-preview/terraces.mp4"
fi
