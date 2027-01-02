#!/usr/bin/env bash
# All six shots use the camera and field of view available in play.
set -euo pipefail
cd "$(dirname "$0")/.."
src=out/skybreak-berm
dst=games/skybreak
shot() {
  magick "out/skybreak-$1.png" -sampling-factor 4:4:4 -quality 95 "$dst/art/berm-$2.jpg"
}
shot berm/clean-chase-1248-gl edge
shot berm/clean-helmet-835-gl helmet
shot berm/hud-tour-124-webgpu load
shot berm/hud-tour-146-webgpu return
shot ridgewalk/fork-gl fork
shot ridgewalk/rut-webgpu rut
shot berm/clean-chase-487-gl air
if [[ -f $src/hud-tour-webgpu.mp4 ]]; then
  mkdir -p "out/skybreak-preview"
  ffmpeg -nostdin -loglevel error -y -i "$src/hud-tour-webgpu.mp4" \
    -c:v libx264 -crf 19 -maxrate 14000k -bufsize 17900k -preset medium -threads 6 \
    -pix_fmt yuv420p -c:a copy -movflags +faststart "out/skybreak-preview/berm.mp4"
fi
