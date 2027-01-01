#!/usr/bin/env bash
# Use the helmet replay from the matching cart build. No interpolated frames.
set -euo pipefail
cd "$(dirname "$0")/.."
ffmpeg -nostdin -loglevel error -y -i out/gate/skybreak/clean.mp4 -t 10.5 -an \
  -vf 'fps=24,scale=736:414:flags=lanczos' -c:v libwebp_anim -loop 0 \
  -quality 66 -compression_level 4 games/skybreak/art/cloudspire.webp
for frame in 175 185 225 300 333 530 568 705; do
  ffmpeg -nostdin -loglevel error -y -i out/gate/skybreak/clean.mp4 \
    -vf "select='eq(n,$frame)'" -frames:v 1 -q:v 2 "games/skybreak/art/helmet-$frame.jpg"
done
mkdir -p games/skybreak/preview
for clip in attract recovery; do
  [[ ${1:-} == --helmet-only ]] && break
  [[ -f "out/gate/skybreak/$clip-webgpu.mp4" ]] || continue
  ffmpeg -nostdin -loglevel error -y -i "out/gate/skybreak/$clip-webgpu.mp4" \
    -c:v libx264 -crf 23 -preset fast -threads 4 -pix_fmt yuv420p -c:a copy -movflags +faststart \
    "games/skybreak/preview/$clip.mp4"
done
ffmpeg -nostdin -loglevel error -y -i out/gate/skybreak/clean.mp4 -map 0:v:0 -map 0:a:0 -c:a copy \
  -c:v libx264 -threads 4 -pix_fmt yuv420p -crf 24 -preset medium -movflags +faststart \
  games/skybreak/preview/cloudspire.mp4
