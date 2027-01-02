#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p out/skybreak-preview
src=out/gate/skybreak
art=games/skybreak/art
font=games/skybreak/assets/fonts/Lato-BlackItalic.ttf
magick "$src/title-webgpu.png" -sampling-factor 4:4:4 -quality 95 "$art/launch.jpg"
for frame in routes demo high-cloudspire high-narrows checkpoint chase gate whip hollow crest approach ember city descent orbit jump chase-wide braking spin land tide mesa frost; do
 magick "$src/$frame-webgpu.png" -sampling-factor 4:4:4 -quality 95 "$art/$frame.jpg"
done
magick -background none -font "$font" -pointsize 280 -fill white label:SKYBREAK -trim +repage -bordercolor none -border 16 -resize 1500x "$art/logo.png"
# Frame the full bike in the replay camera. This shot has no HUD to
# obscure the headline or the silhouette at launcher icon sizes.
hero="$src/telephoto-webgpu.png"
magick "$hero" -gravity center -crop 720x1080+24+0 +repage -resize 800x1200 \
  -gravity North \( -size 800x388 gradient:'#021322e8-#05172700' \) -composite \
  \( "$art/logo.png" -resize 734x \) -geometry +0+38 -composite \
  -font "$font" -pointsize 35 -fill '#ffad49' -annotate +0+168 'DOWNHILL   /   MTB' \
  -sampling-factor 4:4:4 -quality 96 "$art/cover.jpg"
magick "$hero" -gravity center -crop 664x664+24+89 +repage -resize 512x512 "$art/icon.png"
ffmpeg -nostdin -loglevel error -y -i "$src/cameras.mp4" -c:v libx264 -crf 22 -preset fast \
  -threads 4 -pix_fmt yuv420p -c:a copy -movflags +faststart out/skybreak-preview/cameras.mp4
