#!/usr/bin/env bash
# Rebuild the three Cloudspire attempts and the fall gallery from romdev.
set -euo pipefail
cd "$(dirname "$0")/.."
src=out/gate/skybreak
game=games/skybreak
still() {
  magick "$src/drop-$1-webgpu.png" -sampling-factor 4:4:4 -quality 95 "$game/art/retry-$2.jpg"
}
still miss gap
still landing landing
still 6-0-72 crownline
still 3-2-angle1 tidefall
still 4-1-72 cathedral
still 5-1-72 icefall
if [[ ${1:-} != --stills ]]; then
  mkdir -p "out/skybreak-preview"
  for clip in retry recovery rewind; do
    file=$clip
    if [[ $clip == retry ]]; then file=drop-retry; fi
    ffmpeg -nostdin -loglevel error -y -i "$src/$file-webgpu.mp4" \
      -c:v libx264 -crf 20 -maxrate 27M -bufsize 27M -preset medium -threads 6 \
      -pix_fmt yuv420p -c:a copy -movflags +faststart "out/skybreak-preview/$clip.mp4"
  done
fi
