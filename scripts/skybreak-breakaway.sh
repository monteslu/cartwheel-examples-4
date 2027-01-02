#!/usr/bin/env bash
# The helmet and both follow cameras share the same 900 input frames.
set -euo pipefail
cd "$(dirname "$0")/.."
src=out/skybreak-breakaway
dst=games/skybreak
shot() {
  magick "$src/$1-webgpu.png" -sampling-factor 4:4:4 -quality 95 "$dst/art/breakaway-$2.jpg"
}
shot pass-shoulder-410 lead
shot clean-helmet-355 tuck
shot clean-helmet-410 glance
shot pass-shoulder-582 win
shot pass-shoulder-champion gold
shot pass-helmet-worn red
mkdir -p "out/skybreak-preview"
ffmpeg -nostdin -loglevel error -y -i "$src/pass-shoulder-webgpu.mp4" \
  -c:v libx264 -crf 21 -maxrate 25M -bufsize 28M -preset medium -threads 6 \
  -pix_fmt yuv420p -c:a copy -movflags +faststart "out/skybreak-preview/breakaway.mp4"
