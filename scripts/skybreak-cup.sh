#!/usr/bin/env bash
# Use the unedited romdev frames from skybreak-cup.mjs, skybreak-season.mjs
# and the joined Crownline run from skybreak-full.sh webgpu cup.
set -euo pipefail
cd "$(dirname "$0")/.."
src=out/gate/skybreak
art=games/skybreak/art
clip=games/skybreak/preview/cup.mp4
mkdir -p games/skybreak/preview
still() {
  ffmpeg -nostdin -v error -y -i "$src/$1-gl.png" -frames:v 1 -q:v 2 -pix_fmt yuvj444p "$art/$album-$2.jpg"
}
album=cup
if [[ ${1:-} == valley ]]; then
  album=valley
  still field-6-chase-57 hollow
  still field-6-chase-203 dive
  still field-6-shoulder-3524 return
  cp "$src/valley-webgpu.mp4" games/skybreak/preview/valley.mp4
  exit 0
fi
still field-6-chase-74 pack
still field-6-chase-153 air
still cup-6-helmet-74 draft
still season-round-6 finish
# The three opening camera views end at frame 1155.
ffmpeg -nostdin -v error -y -i "$src/cup-webgpu.mp4" -t 19.25 -c:v libx264 \
  -crf 24 -preset medium -maxrate 19M -bufsize 24M -threads 6 -pix_fmt yuv420p -c:a copy -movflags +faststart "$clip"
