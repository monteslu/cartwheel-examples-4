#!/usr/bin/env bash
# Use the helmet replay from the matching cart build. No interpolated frames.
set -euo pipefail
cd "$(dirname "$0")/.."
ffmpeg -nostdin -loglevel error -y -i out/gate/skybreak/helmet.mp4 -an \
  -vf 'fps=24,scale=768:432:flags=lanczos' -c:v libwebp_anim -loop 0 \
  -quality 72 -compression_level 4 games/skybreak/art/cloudspire.webp
