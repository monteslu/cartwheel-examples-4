#!/usr/bin/env bash
# Export the untouched romdev views from tests/skybreak-trail.mjs.
# The full helmet descent to the start of the cliffs runs at 60 Hz.
set -euo pipefail
cd "$(dirname "$0")/.."
src=out/gate/skybreak
dst=games/skybreak
shot() {
  magick "$src/trail-$1-webgpu.png" -sampling-factor 4:4:4 -quality 95 "$dst/art/trail-$2.jpg"
}
shot helmet-530 crest
shot helmet-166 chute
shot helmet-361 climb
shot helmet-651 descent
shot shoulder-823 shoulder
shot hop-chase-539 hop
shot tour-helmet-612 look
shot tour-helmet-778 overlook
mkdir -p "out/skybreak-preview"
ffmpeg -nostdin -loglevel error -y -i "$src/trail-helmet-webgpu.mp4" \
  -c:v libx264 -crf 21 -maxrate 26M -bufsize 28M -preset medium -threads 6 \
  -pix_fmt yuv420p -c:a copy -movflags +faststart "out/skybreak-preview/trail.mp4"
