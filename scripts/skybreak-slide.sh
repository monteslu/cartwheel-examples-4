#!/bin/bash
# Rebuild the stills from the four-catch controller replay.
set -euo pipefail
cd "$(dirname "$0")/.."
src=out/skybreak-slide
dst=games/skybreak
shot() {
  magick "$src/$1.png" -sampling-factor 4:4:4 -quality 95 "$dst/art/slide-$2.jpg"
}
shot clean-shoulder-874-webgpu edge
shot clean-shoulder-968-webgpu bank
shot clean-chase-598-webgpu fall
shot hud-shoulder-1032-gl record
