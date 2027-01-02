#!/usr/bin/env bash
# The launcher uses the side view just as the rider clears the ramp.
# Run tests/skybreak-title.mjs webgpu in romdev first.
set -euo pipefail
cd "$(dirname "$0")/.."
magick out/skybreak-title/launch-webgpu.png -sampling-factor 4:4:4 -quality 92 games/skybreak/art/launch.jpg
