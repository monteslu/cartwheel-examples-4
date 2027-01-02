#!/usr/bin/env bash
# Run tests/skybreak-showdown.mjs webgpu --full in romdev first.
set -euo pipefail
cd "$(dirname "$0")/.."
magick out/skybreak-showdown/tour-shelf-webgpu.png -sampling-factor 4:4:4 -quality 91 games/skybreak/art/high-wire.jpg
