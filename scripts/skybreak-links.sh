#!/usr/bin/env bash
# Export the two linked lines and the landing sequence, with the HUD
# visible for the timing example. Each shot is a complete romdev frame.
set -euo pipefail
cd "$(dirname "$0")/.."
src=out/gate/skybreak
dst=games/skybreak
shot() {
  magick "$src/trail-$1-webgpu.png" -sampling-factor 4:4:4 -quality 95 "$dst/art/links-$2.jpg"
}
shot chain-helmet-1687 three
shot chain-helmet-1189 whip
shot double-shoulder-6252 wall
shot double-shoulder-6266 stadium
shot meadow-helmet-1173 skyline
shot river-helmet-9093 crossing
shot river-helmet-9388 river
mkdir -p "out/skybreak-preview"
ffmpeg -nostdin -loglevel error -y -i "$src/trail-chain-helmet-webgpu.mp4" \
  -c:v libx264 -crf 21 -maxrate 26M -bufsize 28M -preset medium -threads 6 \
  -pix_fmt yuv420p -c:a copy -movflags +faststart "out/skybreak-preview/links.mp4"
