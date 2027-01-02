#!/usr/bin/env bash
# From a romdev run of tests/skybreak-river-run.mjs webgpu --tour.
# Package only the launcher stills. The gameplay recording stays in out/.
set -euo pipefail
cd "$(dirname "$0")/.."
dir=out/skybreak-river-run
magick "$dir/tour-rim-webgpu.png" -sampling-factor 4:4:4 -quality 91 games/skybreak/art/river-run.jpg
magick "$dir/tour-title-webgpu.png" -sampling-factor 4:4:4 -quality 90 games/skybreak/art/launch.jpg
