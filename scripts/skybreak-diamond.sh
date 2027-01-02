#!/usr/bin/env bash
# Each full frame comes from the running cart at 1920x1080.
set -euo pipefail
cd "$(dirname "$0")/.."
dst=games/skybreak
shot() {
  magick "out/skybreak-$1.png" -sampling-factor 4:4:4 -quality 95 "$dst/art/diamond-$2.jpg"
}
shot diamond/off-24-shoulder-clean-374-gl axis
shot diamond/flip-24-shoulder-clean-374-webgpu river
shot diamond/flip-24-shoulder-clean-side190-webgpu traverse
shot diamond/off-18-tour-295-webgpu release
shot diamond/off-18-tour-362-webgpu catch
shot diamond/off-18-tour-board-webgpu board
shot diamond/flip-22-helmet-clean-side162-gl sky
shot diamond/off-6-chase-clean-417-webgpu needle
shot somersault/clean-helmet-487-webgpu ridge
shot somersault/clean-helmet-1234-webgpu edge
shot somersault/clean-helmet-447-webgpu flight

src=out/skybreak-diamond/flip-24-shoulder-clean-webgpu.mp4
if [[ -f $src ]]; then
  mkdir -p "out/skybreak-preview"
  ffmpeg -nostdin -loglevel error -y -i "$src" \
    -c:v libx264 -crf 19 -maxrate 14000k -bufsize 17900k -preset medium -threads 6 \
    -pix_fmt yuv420p -c:a copy -movflags +faststart "out/skybreak-preview/diamond.mp4"
fi
