#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
src=out/gate/skybreak
art=games/skybreak/art
font=games/skybreak/assets/fonts/Lato-BlackItalic.ttf
magick "$src/title-webgpu.png" -sampling-factor 4:4:4 -quality 95 "$art/launch.jpg"
for frame in routes demo high-cloudspire high-narrows checkpoint chase gate whip hollow crest approach ember city descent orbit jump shoulder chase-wide braking spin land tide mesa frost; do
 magick "$src/$frame-webgpu.png" -sampling-factor 4:4:4 -quality 95 "$art/$frame.jpg"
done
magick -background none -font "$font" -pointsize 280 -fill white label:SKYBREAK -trim +repage -bordercolor none -border 16 -resize 1500x "$art/logo.png"
magick "$src/chase-webgpu.png" -gravity center -crop 720x1080+0+0 +repage -resize 800x1200 -gravity North -fill '#061322dd' -draw 'rectangle 0,0 800,236' \( "$art/logo.png" -resize 734x \) -geometry +0+38 -composite -font "$font" -pointsize 35 -fill '#ff7829' -annotate +0+168 'DOWNHILL   /   MTB' -quality 96 "$art/cover.jpg"
magick "$src/chase-webgpu.png" -gravity center -crop 660x660+55-80 +repage -resize 512x512 "$art/icon.png"
