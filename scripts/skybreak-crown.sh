#!/usr/bin/env bash
# Rebuild only from in-game captures. Collect the stills and recording
# with tests/skybreak-crown.mjs gl, gl --soil and webgpu --video.
set -euo pipefail
cd "$(dirname "$0")/.."
src=out/gate/skybreak/crown-helmet
art=games/skybreak/art
clip=games/skybreak/preview/crownline.mp4
mkdir -p games/skybreak/preview
for pair in '215 crownline' '188 crown-spin' '57 crown-bowl' '478 crown-river' '1785 crown-cliffs'; do
  read -r frame name <<< "$pair"
  ffmpeg -nostdin -y -loglevel error -i "$src-$frame-gl.png" -frames:v 1 -q:v 2 "$art/$name.jpg"
done
ffmpeg -nostdin -y -loglevel error -i "$src-webgpu.mp4" -c:v libx264 -preset medium -crf 25 \
  -threads 5 -pix_fmt yuv420p -c:a copy -movflags +faststart "$clip"
ffmpeg -nostdin -y -loglevel error -i "$src-webgpu.mp4" -ss 1.8 -t 6.8 -an \
  -vf 'fps=20,scale=736:414:flags=lanczos' -c:v libwebp_anim -loop 0 \
  -quality 68 -compression_level 4 "$art/crownline.webp"
