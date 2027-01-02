#!/usr/bin/env bash
# Run tests/skybreak-river-run.mjs webgpu --wire --tour in romdev first.
set -euo pipefail
cd "$(dirname "$0")/.."
magick out/skybreak-high-wire/tour-shelf-webgpu.png -sampling-factor 4:4:4 -quality 91 games/skybreak/art/high-wire.jpg
