#!/usr/bin/env bash
# Whole 1080p frames from the cart, with Helmet selected and HUD off.
# Run tests/skybreak-bigair.mjs gl --spot=18 --clean --helmet and
# tests/skybreak-berm.mjs webgpu --eagle --clean --helmet --full.
set -euo pipefail
cd "$(dirname "$0")/.."
shot() {
  magick "out/skybreak-$1.png" -sampling-factor 4:4:4 -quality 95 "games/skybreak/art/earth-$2.jpg"
}
shot bigair/18-helmet-clean-124-gl clay
shot bigair/18-helmet-clean-235-gl lip
shot eagle/clean-helmet-128-webgpu bank
shot eagle/clean-helmet-266-webgpu hollow
shot eagle/clean-helmet-453-webgpu eagle
shot eagle/clean-helmet-578-webgpu spur
shot eagle/clean-helmet-763-webgpu bend
shot eagle/clean-helmet-1218-webgpu fork
