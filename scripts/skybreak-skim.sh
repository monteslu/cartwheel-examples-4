#!/usr/bin/env bash
# From a romdev run of tests/skybreak-ford.mjs gl --midday --chase --skim.
# Only the launcher still belongs in the cart. Leave recordings in out/.
set -euo pipefail
cd "$(dirname "$0")/.."
dir=out/skybreak-ford
cmp "$dir/day-skim-hud-chase-orbit-gl.png" "$dir/day-skim-hud-chase-repeat-gl.png"
magick "$dir/day-skim-hud-chase-orbit-gl.png" -sampling-factor 4:4:4 -quality 92 games/skybreak/art/skim.jpg
