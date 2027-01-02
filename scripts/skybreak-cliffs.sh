#!/usr/bin/env bash
# Run tests/skybreak-notches.mjs with the selectors in each comment.
# All pictures are full size. The preview is a continuous take including
# the in-game slow motion replay.
set -euo pipefail
cd "$(dirname "$0")/.."
dst=games/skybreak
shot() {
  magick "out/skybreak-notches/$1.png" -sampling-factor 4:4:4 -quality 95 "$dst/art/gap-$2.jpg"
}
# webgpu --all --midday --shoulder --clean
shot day-25-shoulder-clean-257-webgpu approach
shot day-25-shoulder-clean-324-webgpu invert
# gl --all --midday --clean
shot day-25-helmet-clean-257-gl lip
# gl --spot=25 --midday --shoulder
shot day-25-shoulder-287-gl meters
shot day-25-shoulder-361-gl pump
shot day-25-shoulder-382-gl roll
# webgpu --spot=26 --shoulder --clean
shot late-26-shoulder-clean-250-webgpu bowl

# webgpu --spot=25 --midday --shoulder --clean --video
src=out/skybreak-notches/day-25-shoulder-clean-webgpu.mp4
if [[ -f "$src" ]]; then
  mkdir -p "out/skybreak-preview"
  ffmpeg -nostdin -loglevel error -y -i "$src" \
    -c:v libx264 -crf 16 -maxrate 23500k -bufsize 28700k -preset medium -threads 6 \
    -pix_fmt yuv420p -c:a copy -movflags +faststart "out/skybreak-preview/cliffs.mp4"
fi

# node tests/skybreak-seven.mjs gl --tour --midday
finish=out/skybreak-seven/day-tour-hud-gl-13541.png
if [[ -f "$finish" ]]; then
  magick "$finish" -sampling-factor 4:4:4 -quality 95 "$dst/art/gap-seven.jpg"
fi
