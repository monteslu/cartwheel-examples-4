#!/usr/bin/env bash
# Record skybreak-sprints.mjs webgpu --crown once with --video and once without it.
set -euo pipefail
cd "$(dirname "$0")/.."
src=out/gate/skybreak
dst=games/skybreak
photo() {
  magick "$src/sprint-$1-24-webgpu.png" -sampling-factor 4:4:4 -quality 95 "$dst/art/sprint-$2.jpg"
}
photo start select
photo air lip
photo arch line
photo finish gold
mkdir -p "out/skybreak-preview"
ffmpeg -nostdin -loglevel error -y -i "$src/sprint-24-webgpu.mp4" \
  -c:v libx264 -crf 22 -maxrate 25M -bufsize 36M -preset medium -threads 6 -pix_fmt yuv420p -c:a copy -movflags +faststart \
  "out/skybreak-preview/sprint.mp4"
