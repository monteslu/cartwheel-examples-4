#!/usr/bin/env bash
# Use the same WebGPU build for the sprint finish, close-up and cockpit.
set -euo pipefail
cd "$(dirname "$0")/.."
source_dir=out/gate/skybreak
game=games/skybreak
still() {
  magick "$source_dir/$1-webgpu.png" -sampling-factor 4:4:4 -quality 95 "$game/art/$2.jpg"
}
still sprint-roll-24 sprint-gold
still sprint-look-24-2 finish-rider
still sprint-plain-24 finish-side
still shoulder shoulder
still chase-wide chase-wide
mkdir -p "out/skybreak-preview"
ffmpeg -nostdin -loglevel error -y -i "$source_dir/finish-line-webgpu.mp4" \
  -c:v libx264 -crf 20 -maxrate 28M -bufsize 28M -preset medium -threads 6 \
  -pix_fmt yuv420p -c:a copy -movflags +faststart "out/skybreak-preview/finish.mp4"
