#!/usr/bin/env bash
# Reproduce the screenshot gallery and the uncut 15-second camera run.
set -euo pipefail
cd "$(dirname "$0")/.."
src=out/skybreak-highland
dst=games/skybreak
shot() {
  magick "$src/$1.png" -sampling-factor 4:4:4 -quality 95 "$dst/art/highland-$2.jpg"
}
shot tour-1204-webgpu ledge
shot tour-1020-webgpu drop
shot tour-1387-webgpu bend
shot chase-1169-webgpu lift
shot chase-1314-webgpu fork
shot ../skybreak-balance/link-clean-shoulder-496-gl high
mkdir -p "out/skybreak-preview"
ffmpeg -nostdin -loglevel error -y -i "$src/tour-webgpu.mp4" \
  -c:v libx264 -crf 20 -maxrate 27M -bufsize 30M -preset medium -threads 6 \
  -pix_fmt yuv420p -c:a copy -movflags +faststart "out/skybreak-preview/highland.mp4"
