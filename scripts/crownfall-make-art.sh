#!/usr/bin/env bash
# Run tests/crownfall-art.mjs, tests/crownfall-rainbow.mjs and tests/crownfall-pad.mjs on romdev first.
set -euo pipefail
cd "$(dirname "$0")/.."
for frame in title opening ready aim impact runes bolt four late rainbow siege; do
  magick "out/gate/crownfall/$frame-webgpu.png" -sampling-factor 4:4:4 -quality 94 "games/crownfall/art/$frame.jpg"
done
src=out/gate/crownfall
art=games/crownfall/art
magick "$src/cover-webgpu.png" -gravity center -crop 720x1080+0+0 +repage -resize 800x1200 -sampling-factor 4:4:4 -quality 96 "$art/cover.jpg"
magick "$src/icon-webgpu.png" -gravity center -crop 1000x1000+0+0 +repage -resize 512x512 "$art/icon.png"
magick "$src/background-webgpu.png" -sampling-factor 4:4:4 -quality 94 "$art/background.jpg"
magick "$src/logo-webgpu.png" -fuzz 2% -transparent black -trim +repage -bordercolor none -border 14 "$art/logo.png"
