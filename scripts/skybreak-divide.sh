#!/bin/bash
# Preserve the 1920 x 1080 game frame, including the optical zoom.
set -euo pipefail
cd "$(dirname "$0")/.."
shot() {
  magick "out/skybreak-$1.png" -sampling-factor 4:4:4 -quality 95 "games/skybreak/art/divide-$2.jpg"
}
shot slide/clean-tour-532-gl drop
shot highland/tour-1204-webgpu ledge
shot divide/view-summit-three-webgpu river
shot divide/view-summit-seven-1-gl peak
