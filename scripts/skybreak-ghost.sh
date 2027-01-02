#!/usr/bin/env bash
# Use a round trip through a real save for the rematch footage.
# Collect stills with tests/skybreak-ghost.mjs webgpu --crown and
# the clip with the same command plus --video.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p out/skybreak-preview
source=out/gate/skybreak/ghost-crown-webgpu
art=games/skybreak/art
for pair in '487 ghost-pass' '531 ghost-merge' '618 ghost-jump'; do
  read -r frame file <<< "$pair"
  ffmpeg -nostdin -loglevel error -y -i "$source-$frame.png" -frames:v 1 -q:v 2 "$art/$file.jpg"
done
# The full rematch has the same two lines at the first fork, then
# moves to Chase so the second outside gate comes into view.
capture=(-i "$source.mp4")
if [ "${1:-}" = --full ]; then
  capture=(-ss 5.766666667 -i out/gate/skybreak/personal-webgpu.mp4 -t 9.8)
fi
ffmpeg -nostdin -y -loglevel error "${capture[@]}" -c:v libx264 -preset medium -crf 24 \
  -threads 5 -pix_fmt yuv420p -c:a aac -b:a 192k -movflags +faststart out/skybreak-preview/ghost.mp4
