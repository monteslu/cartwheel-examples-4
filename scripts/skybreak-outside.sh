#!/usr/bin/env bash
# Live play including the boost and the merge, with the display on.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p out/skybreak-preview
clip=out/gate/skybreak/crown-outside-chase-gl.mp4
for pair in '130 split' '161 pass' '537 drop'; do
  read -r frame name <<< "$pair"
  ffmpeg -nostdin -loglevel error -y -i "$clip" -vf "select='eq(n,$frame)'" \
    -frames:v 1 -q:v 2 "games/skybreak/art/outside-$name.jpg"
done
ffmpeg -nostdin -loglevel error -y -i "$clip" -c:v libx264 -threads 5 -crf 23 -preset medium \
  -pix_fmt yuv420p -c:a copy -movflags +faststart out/skybreak-preview/outside.mp4
