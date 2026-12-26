#!/usr/bin/env bash
# Use the two chase recordings from the same WebGPU --banks pass.
set -euo pipefail
cd "$(dirname "$0")/.."
src=out/gate/skybreak
mkdir -p games/skybreak/preview
ffmpeg -nostdin -loglevel error -y -i "$src/bank-cloudspire.mp4" -i "$src/bank-narrows.mp4" \
  -filter_complex '[0:v][0:a][1:v][1:a]concat=n=2:v=1:a=1[v][a]' -map '[v]' -map '[a]' \
  -c:v libx264 -crf 22 -preset fast -threads 4 -pix_fmt yuv420p -c:a aac -movflags +faststart \
  games/skybreak/preview/banks.mp4
