#!/usr/bin/env bash
# Both cameras ride the same bank, outside line and three linked jumps.
set -euo pipefail
cd "$(dirname "$0")/.."
src=out/gate/skybreak
dst=games/skybreak
shot() {
  magick "$src/direct-$1-webgpu.png" -sampling-factor 4:4:4 -quality 95 "$dst/art/$2.jpg"
}
shot helmet-1362 direct-rim
shot helmet-1182 direct-split
shot helmet-1452 direct-pump
shot shoulder-1002 direct-bank
shot shoulder-1212 direct-hop
shot shoulder-1362 shoulder
mkdir -p "out/skybreak-preview"
ffmpeg -nostdin -loglevel error -y -i "$src/direct-helmet-webgpu.mp4" \
  -c:v libx264 -crf 21 -maxrate 25M -bufsize 28M -preset medium -threads 6 \
  -pix_fmt yuv420p -c:a copy -movflags +faststart "out/skybreak-preview/direct.mp4"
