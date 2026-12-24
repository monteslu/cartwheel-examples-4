#!/usr/bin/env bash
# Run tests/trashkingdoms-play.mjs on romdev first.
set -euo pipefail
cd "$(dirname "$0")/.."
for frame in title orders zoom bridge siege fight boss honks plunger brutus baron denied gate bulldog tactics crew chapter wash wash-boss court-escort court-story fondue fondue-boss freeze freeze-boss luna luna-boss; do
  magick "out/gate/trashkingdoms/$frame-webgpu.png" -sampling-factor 4:4:4 -quality 94 "games/trashkingdoms/art/$frame.jpg"
done
src=out/gate/trashkingdoms
art=games/trashkingdoms/art
magick "$src/cover-webgpu.png" -gravity center -crop 720x1080+0+0 +repage -resize 800x1200 -sampling-factor 4:4:4 -quality 96 "$art/cover.jpg"
magick "$src/icon-webgpu.png" -gravity center -crop 1000x1000+0+0 +repage -resize 512x512 "$art/icon.png"
magick "$src/background-webgpu.png" -sampling-factor 4:4:4 -quality 94 "$art/background.jpg"
magick "$src/logo-webgpu.png" -fuzz 2% -transparent black -trim +repage -bordercolor none -border 14 "$art/logo.png"
