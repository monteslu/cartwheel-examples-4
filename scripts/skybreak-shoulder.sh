#!/usr/bin/env bash
# Use the second segment of the continuous --full race for the lower turns.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p out/skybreak-preview
src=out/gate/skybreak
art=games/skybreak/art
ffmpeg -nostdin -loglevel error -y -i "$src/run-webgpu-1.mp4" \
  -vf 'fps=20,scale=640:360:flags=lanczos' -an -c:v libwebp_anim -loop 0 \
  -quality 61 -compression_level 4 "$art/shoulder.webp"
ffmpeg -nostdin -loglevel error -y -ss 7 -i "$src/run-webgpu-1.mp4" \
  -frames:v 1 -q:v 2 "$art/shoulder-turn.jpg"
ffmpeg -nostdin -loglevel error -y -ss 9.5 -i "$src/run-webgpu-2.mp4" \
  -frames:v 1 -q:v 2 "$art/chase-lower.jpg"
ffmpeg -nostdin -loglevel error -y -i "$src/run-webgpu-1.mp4" -map 0:v:0 -map 0:a:0 \
  -c:v libx264 -threads 4 -pix_fmt yuv420p -crf 24 -preset medium -c:a copy \
  -movflags +faststart out/skybreak-preview/shoulder.mp4
