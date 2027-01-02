#!/usr/bin/env bash
# Run tests/skybreak-river-run.mjs webgpu --rain --midday --grid --tour in romdev first.
set -euo pipefail
cd "$(dirname "$0")/.."
src=out/skybreak-after-rain
art=games/skybreak/art
magick "$src/tour-close-webgpu.png" -sampling-factor 4:4:4 -quality 92 "$art/after-rain.jpg"
