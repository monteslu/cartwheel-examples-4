#!/usr/bin/env bash
# Rebuild with tests/skybreak-edge.mjs. Capture on WebGPU with
# --trigger and --clean --chase, and GL with --clean --shoulder.
# The uncut Helmet take uses WebGPU --trigger --clean --video.
set -euo pipefail
cd "$(dirname "$0")/.."
dst=games/skybreak
shot() {
  magick "out/skybreak-edge/$1.png" -sampling-factor 4:4:4 -quality 95 "$dst/art/edge-$2.jpg"
}
shot clean-shoulder-65-gl brink
shot clean-shoulder-84-gl carve
shot clean-chase-287-webgpu approach
shot clean-shoulder-501-gl over
shot hud-helmet-65-webgpu tuck
shot hud-helmet-75-webgpu turn
shot clean-shoulder-626-gl chalk
shot hud-helmet-682-webgpu line
shot hud-helmet-705-webgpu payout
shot clean-chase-687-webgpu valley

src=out/skybreak-edge/clean-helmet-webgpu.mp4
if [[ -f $src ]]; then
  mkdir -p "out/skybreak-preview"
  ffmpeg -nostdin -loglevel error -y -i "$src" \
    -c:v libx264 -crf 16 -maxrate 21200k -bufsize 28700k -preset medium -threads 6 \
    -pix_fmt yuv420p -c:a copy -movflags +faststart "out/skybreak-preview/edge.mp4"
fi
