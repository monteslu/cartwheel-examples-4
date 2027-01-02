#!/usr/bin/env bash
# Match the frames in the replay tests. Keep the cart's sound and timing.
set -euo pipefail
cd "$(dirname "$0")/.."
src=out/skybreak-balance
dst=games/skybreak
shot() {
  magick "$src/$1.png" -sampling-factor 4:4:4 -quality 95 "$dst/art/balance-$2.jpg"
}
shot clean-shoulder-641-webgpu manual
shot orbit-clean-helmet-629-webgpu edge
shot orbit-clean-helmet-496-webgpu flight
shot link-hold-helmet-721-gl combo
shot orbit-clean-shoulder-836-webgpu bank
mkdir -p "out/skybreak-preview"
ffmpeg -nostdin -loglevel error -y -i "$src/orbit-clean-helmet-webgpu.mp4" \
  -c:v libx264 -crf 21 -maxrate 25M -bufsize 28M -preset medium -threads 6 \
  -pix_fmt yuv420p -c:a copy -movflags +faststart "out/skybreak-preview/balance.mp4"
