#!/bin/bash
# Still frames from two real runs, including the ride on the earned bike.
set -euo pipefail
cd "$(dirname "$0")/.."
src=out/skybreak-sweep
dst=games/skybreak
shot() {
  magick "$src/$1.png" -sampling-factor 4:4:4 -quality 95 "$dst/art/sweep-$2.jpg"
}
shot clean-tour-reward-557-gl aurora
shot clean-tour-reward-1246-gl bars
shot hud-shoulder-866-webgpu climb
shot hud-shoulder-1766-webgpu pass
shot hud-shoulder-1986-webgpu win
shot hud-shoulder-reward-guide-webgpu guide
mkdir -p "out/skybreak-preview"
ffmpeg -nostdin -loglevel error -y -i "$src/hud-tour-webgpu.mp4" \
  -c:v libx264 -crf 19 -maxrate 12500k -bufsize 18200k -preset medium -threads 6 \
  -pix_fmt yuv420p -c:a copy -movflags +faststart "out/skybreak-preview/sweep.mp4"
