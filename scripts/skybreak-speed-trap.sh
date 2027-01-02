#!/usr/bin/env bash
# Run tests/skybreak-speed-trap.mjs webgpu --tour in romdev first.
set -euo pipefail
cd "$(dirname "$0")/.."
src=out/skybreak-speed-trap
art=games/skybreak/art
magick "$src/tour-approach-12-webgpu.png" -sampling-factor 4:4:4 -quality 91 "$art/speed-trap.jpg"
magick "$src/tour-menu-webgpu.png" -sampling-factor 4:4:4 -quality 91 "$art/launch.jpg"
