#!/usr/bin/env bash
# Run skybreak-ridgewalk.mjs gl --city, webgpu --city --midday,
# then skybreak-edge.mjs gl --clean --shoulder --video.
set -euo pipefail
cd "$(dirname "$0")/.."
dst=games/skybreak
shot() {
  magick "out/skybreak-$1.png" -sampling-factor 4:4:4 -quality 95 "$dst/art/port-$2.jpg"
}
shot ridgewalk/city-crest-gl ridge
shot ridgewalk/noon-river-webgpu river
shot ridgewalk/noon-clock-webgpu exchange
shot ridgewalk/noon-arc-webgpu park
shot ridgewalk/noon-fork-webgpu bend
src=out/skybreak-edge/clean-shoulder-gl.mp4
if [[ -f $src ]]; then
  for t in 432 492 621 706; do
    ffmpeg -nostdin -loglevel error -y -ss "$(awk -v f="$t" 'BEGIN {print (f-1)/60}')" -i "$src" \
      -frames:v 1 -f image2pipe -vcodec png - | magick png:- -sampling-factor 4:4:4 -quality 96 "$dst/art/port-$t.jpg"
  done
  mkdir -p "out/skybreak-preview"
  ffmpeg -nostdin -loglevel error -y -i "$src" \
    -c:v libx264 -crf 16 -maxrate 20900k -bufsize 27600k -preset medium -threads 6 \
    -pix_fmt yuv420p -c:a copy -movflags +faststart "out/skybreak-preview/riverfront.mp4"
fi
