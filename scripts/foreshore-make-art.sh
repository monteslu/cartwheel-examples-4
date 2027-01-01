#!/usr/bin/env bash
# Run the WebGPU practice, Open and Slalom tests first. All gameplay stills keep the original
# resolution and framing. The portrait cover and icon use the title camera.
set -euo pipefail
cd "$(dirname "$0")/.."
src=out/gate/foreshore
art=games/foreshore/art
font=games/foreshore/assets/fonts/Lato-BlackItalic.ttf
capture() {
  magick "$src/$1-webgpu.png" -sampling-factor 4:4:4 -quality 96 "$art/${2:-$1}.jpg"
}
capture title
capture tuck
capture slide
capture close pass
capture hatch
capture window lesson
capture narrow slalom
capture cliff
capture overtake
capture harbour
capture finish
magick -background none -font "$font" -pointsize 280 -fill white label:FORESHORE \
  -trim +repage -bordercolor none -border 16 -resize 1500x "$art/logo.png"
magick "$src/title-webgpu.png" -crop 620x930+834+0 +repage -resize 800x1200 \
  -gravity North \( -size 800x512 gradient:'#071327fa-#07132700' \) -composite \
  \( "$art/logo.png" -resize 736x \) -geometry +0+82 -composite \
  -font "$font" -pointsize 30 -kerning 6 -fill '#ff8d50' -annotate +0+201 'GULL POINT' \
  -fill '#ff692b' -draw 'rectangle 346,62 420,67' \
  -fill '#fff2df' -draw 'rectangle 424,62 442,67' \
  -fill '#79e1ed' -draw 'rectangle 446,62 452,67' \
  -sampling-factor 4:4:4 -quality 96 "$art/cover.jpg"
magick "$src/title-webgpu.png" -crop 584x584+875+301 +repage -resize 512x512 "$art/icon.png"

if [[ -f "$src/learn-to-ride-webgpu.mp4" ]]; then
  mkdir -p games/foreshore/preview
  ffmpeg -nostdin -loglevel error -y -threads 5 -i "$src/learn-to-ride-webgpu.mp4" \
    -c:v libx264 -crf 18 -maxrate 10800k -bufsize 16700k -preset medium -threads 7 \
    -pix_fmt yuv420p -c:a copy -movflags +faststart games/foreshore/preview/learn-to-ride.mp4
fi

if [[ -f "$src/slalom-webgpu.mp4" ]]; then
  mkdir -p games/foreshore/preview
  ffmpeg -nostdin -loglevel error -y -threads 4 -ss 3 -i "$src/slalom-webgpu.mp4" \
    -t 24 -c:v libx264 -crf 18 -maxrate 12700k -bufsize 17000k -preset medium -threads 6 \
    -pix_fmt yuv420p -c:a aac -b:a 196k -movflags +faststart games/foreshore/preview/slalom.mp4
fi
