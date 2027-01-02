#!/usr/bin/env bash
# Run the WebGPU practice, Open, Pack, Squall, stance (--pack), pursuit, sprint, Slalom, ghost, review and drill tests first.
# For --pass, run node tests/foreshore-pass.mjs webgpu without --film.
# For --coast, run foreshore-play.mjs webgpu --traffic and foreshore-pursuit.mjs webgpu.
# Stills keep the original framing. The cover and icon crop a coast frame from Open.
set -euo pipefail
cd "$(dirname "$0")/.."
src=out/gate/foreshore
art=games/foreshore/art
font=games/foreshore/assets/fonts/Lato-BlackItalic.ttf
capture() {
  magick "$src/$1-webgpu.png" -sampling-factor 4:4:4 -quality "${3:-96}" "$art/${2:-$1}.jpg"
}
capture_coast() {
  capture close pass 87
  capture pair825 paired-slide 87
}
if [[ "${1:-}" == --coast ]]; then
  capture_coast
  exit 0
fi
if [[ "${1:-}" == --pass ]]; then
  capture kestrelHome title 89
  capture pass789 kestrel 87
  exit 0
fi
if [[ "${1:-}" == --cup ]]; then
  capture cupTitle title 89
  capture cupFinish cup 86
  exit 0
fi
capture controls title 89
capture rearPack1150 look-back 87
if [[ "${1:-}" == --controls ]]; then exit 0; fi
capture group1143 pack 90
capture packRail611 pack-slide 90
capture tuck
capture slide
capture_coast
capture hatch
capture wet1008 squall
capture wetPair840 rain-slide
capture window lesson
capture inside drill
capture escape recovery
capture narrow slalom
capture paceTurn ghost
capture cliff
capture overtake
capture duel2588 pursuit
capture heat0at390 sprint
capture photo decision
capture harbour
capture rail1072 duel
capture rail2602 replay
capture salute240 finish
magick -background none -font "$font" -pointsize 280 -fill white label:FORESHORE \
  -trim +repage -bordercolor none -border 16 -resize 1500x "$art/logo.png"
magick "$src/coast-webgpu.png" -crop 570x855+665+70 +repage -resize 800x1200 \
  -gravity North \( -size 800x210 gradient:'#110b1bf8-#12092100' \) -composite \
  \( "$art/logo.png" -resize 736x \) -geometry +0+59 -composite \
  -font "$font" -pointsize 30 -kerning 6 -fill '#fff1d9' -annotate +0+182 'GULL POINT' \
  -fill '#ff692b' -draw 'rectangle 346,39 420,44' \
  -fill '#fff2df' -draw 'rectangle 424,39 442,44' \
  -fill '#79e1ed' -draw 'rectangle 446,39 452,44' \
  -sampling-factor 4:4:4 -quality 96 "$art/cover.jpg"
magick "$src/coast-webgpu.png" -crop 570x570+660+296 +repage -resize 512x512 "$art/icon.png"

if [[ -f "$src/learn-to-ride-webgpu.mp4" ]]; then
  mkdir -p out/foreshore-preview
  ffmpeg -nostdin -loglevel error -y -threads 5 -i "$src/learn-to-ride-webgpu.mp4" \
    -c:v libx264 -crf 18 -maxrate 10800k -bufsize 16700k -preset medium -threads 7 \
    -pix_fmt yuv420p -c:a copy -movflags +faststart out/foreshore-preview/learn-to-ride.mp4
fi

if [[ -f "$src/slalom-webgpu.mp4" ]]; then
  mkdir -p out/foreshore-preview
  ffmpeg -nostdin -loglevel error -y -threads 4 -ss 3 -i "$src/slalom-webgpu.mp4" \
    -t 24 -c:v libx264 -crf 18 -maxrate 12700k -bufsize 17000k -preset medium -threads 6 \
    -pix_fmt yuv420p -c:a aac -b:a 196k -movflags +faststart out/foreshore-preview/slalom.mp4
fi

if [[ -f "$src/personal-best-webgpu.mp4" ]]; then
  mkdir -p out/foreshore-preview
  ffmpeg -nostdin -loglevel error -y -threads 4 -ss 9 -i "$src/personal-best-webgpu.mp4" \
    -t 24 -c:v libx264 -crf 17 -maxrate 13400k -bufsize 17200k -preset slow -threads 8 \
    -pix_fmt yuv420p -c:a aac -b:a 196k -movflags +faststart out/foreshore-preview/personal-best.mp4
fi

if [[ -f "$src/instant-replay-webgpu.mp4" ]]; then
  mkdir -p out/foreshore-preview
  ffmpeg -nostdin -loglevel error -y -threads 4 -i "$src/instant-replay-webgpu.mp4" \
    -t 24 -c:v libx264 -crf 16 -maxrate 13100k -bufsize 16M -preset medium -threads 6 \
    -pix_fmt yuv420p -c:a copy -movflags +faststart out/foreshore-preview/instant-replay.mp4
fi

# The missed pass, second attempt and sprint. Cut before the bend so
# the practice inputs, the finish and the coast run uninterrupted.
if [[ -f "$src/corner-drills-webgpu.mp4" ]]; then
  mkdir -p out/foreshore-preview
  ffmpeg -nostdin -loglevel error -y -threads 4 -ss 25 -i "$src/corner-drills-webgpu.mp4" \
    -c:v libx264 -crf 16 -maxrate 12000k -bufsize 17200k -preset medium -threads 6 \
    -pix_fmt yuv420p -c:a aac -b:a 224k -movflags +faststart out/foreshore-preview/corner-drills.mp4
fi

# node tests/foreshore-play.mjs webgpu --film
# The unbroken second half of the race, including the final pass.
if [[ -f "$src/gull-point-webgpu.mp4" ]]; then
  mkdir -p out/foreshore-preview
  ffmpeg -nostdin -loglevel error -y -threads 4 -ss 23 -i "$src/gull-point-webgpu.mp4" \
    -c:v libx264 -crf 16 -maxrate 13500k -bufsize 17500k -preset medium -threads 6 \
    -pix_fmt yuv420p -c:a aac -b:a 224k -movflags +faststart out/foreshore-preview/pursuit.mp4
fi

# node tests/foreshore-sprints.mjs webgpu --film
# All three heats from the same run with the finish review.
if [[ -f "$src/sprint-match-webgpu.mp4" ]]; then
  mkdir -p out/foreshore-preview
  ffmpeg -nostdin -loglevel error -y -threads 4 -i "$src/sprint-match-webgpu.mp4" \
    -c:v libx264 -crf 16 -maxrate 9200k -bufsize 12000k -preset medium -threads 6 \
    -pix_fmt yuv420p -c:a copy -movflags +faststart out/foreshore-preview/sprints.mp4
fi
