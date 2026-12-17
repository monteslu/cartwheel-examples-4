#!/usr/bin/env bash
# Run tests/crownfall-pad.mjs on romdev first.
set -euo pipefail
cd "$(dirname "$0")/.."
for frame in title opening ready aim impact runes bolt four late; do
  magick "out/gate/crownfall/$frame-webgpu.png" -sampling-factor 4:4:4 -quality 94 "games/crownfall/art/$frame.jpg"
done
