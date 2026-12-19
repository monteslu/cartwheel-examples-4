#!/usr/bin/env bash
# Groundswell's launcher art and README shots from the cart itself, through romdev (scripts/groundswell-burst.mjs): the town by the
# shore (the showcase command) with the HUD for the shots, without it for the background, title, cover and icon; close
# and wide; the last battle of a match; the small map with the focus on it. ROMDEV_URL picks the server.
#   scripts/groundswell-make-art.sh <set>     the README shots are named for the set (art/<set>-1.jpg ...): a new one each time, as
#                                 browsers keep the old pictures; the last set goes, and the README names the new one
# For GPU pool hosts without ImageMagick, run with --capture on the host and fetch
# out/gate/groundswell-<set>. Run with --compose locally to use those exact PNGs.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
SET=${1:?the name of the new set of README shots}
[[ $SET =~ ^[a-z0-9]+$ ]] || { echo 'Use lowercase letters and numbers for the set' >&2; exit 1; }
MODE=${2:---all}
case $MODE in --capture|--compose|--all) ;; *) echo "unknown mode $MODE" >&2; exit 1;; esac
SHOTS=out/gate/groundswell-$SET
A=games/groundswell/art
T=out/groundswell-art
mkdir -p "$T" "$A"
if [[ $MODE != --compose ]]; then
mkdir -p "$SHOTS"
B="node scripts/groundswell-burst.mjs"
$B art-town --pre 10 --cmd showcase --settle 760 --frames 2 --every 2 >/dev/null
$B art-clean --env GROUNDSWELL_NO_HUD=1 --pre 10 --cmd showcase --settle 760 --frames 2 --every 2 >/dev/null
$B art-close --env GROUNDSWELL_NO_HUD=1 --pre 10 --cmd "showcase few" --cmd "goto 72.2 127.2" --cmd "step 0" --settle 2560 --frames 2 --every 2 >/dev/null
$B art-wide --env GROUNDSWELL_NO_HUD=1 --pre 10 --cmd showcase --cmd "step 2" --settle 760 --frames 2 --every 2 >/dev/null
$B art-battle --pre 10 --cmd "seed 3" --cmd "step 0" --cmd "clash 40 40 12" --settle 900 --frames 2 --every 2 >/dev/null
$B art-map --pre 10 --cmd "seed 2" --cmd "rival 1" --cmd "warp 150" --cmd "warp 150" --cmd "warp 60" --settle 30 --pad "west@4;@16;west@4;@16;right@24;@10" --frames 1 --every 74 >/dev/null
P() { n=$1; shift; $B art-$n --env GROUNDSWELL_NO_HUD=1 --pre 10 --cmd showcase --settle 200 "$@" --every "${@: -1}" >/dev/null; }
P quake --then "power 0 66 130 1" --frames 300
P mire --then "power 1 66 130 1" --frames 700
P mount --then "power 3 66 130 1" --frames 1180
P tide --then "power 4 66 130 1" --frames 520
P hero --then "hero -1.5 1.5" --frames 80
$B art-call --env GROUNDSWELL_NO_HUD=1 --pre 10 --cmd "seed 2" --cmd "rival 1" --cmd "warp 150" --cmd "warp 150" --cmd "warp 120" --cmd "goto 128 128" --cmd "power 5 128 128 0" --settle 3960 --frames 2 --every 2 >/dev/null
$B art-valley --env GROUNDSWELL_NO_HUD=1 --pre 10 --cmd "world 3" --cmd "goto 88 145" --cmd "step 1" --settle 540 --frames 2 --every 2 >/dev/null
$B art-chart --pre 10 --cmd "chart 10" --settle 120 --frames 2 --every 2 >/dev/null
$B art-snow --pre 10 --cmd "world 8" --cmd "warp 150" --cmd "warp 150" --cmd "step 1" --settle 120 --frames 2 --every 2 >/dev/null
$B art-fen --pre 10 --cmd "world 10" --cmd "warp 150" --cmd "goto 191 127" --cmd "power 1 191 127 0" --settle 350 --frames 2 --every 2 >/dev/null
$B art-landfall --pre 10 --cmd "world 1" --cmd "aim 5" --settle 120 --frames 2 --every 2 >/dev/null
for scene in town clean close wide battle map quake mire mount tide hero call valley chart snow fen landfall; do
  cp "$(ls out/burst/art-"$scene"/*.png | tail -1)" "$SHOTS/art-$scene.png"
  rm -rf "out/burst/art-$scene" "out/art-$scene.gif"
done
fi
if [[ $MODE == --capture ]]; then exit 0; fi
pick() { echo "$SHOTS/$1.png"; }
for scene in chart snow fen landfall; do
  convert "$(pick art-$scene)" -sampling-factor 4:4:4 -quality 93 "$A/$SET-$scene.jpg"
done
convert "$(pick art-valley)" -sampling-factor 4:4:4 -quality 93 "$A/$SET-6.jpg"
convert "$(pick art-town)" -sampling-factor 4:4:4 -quality 93 "$A/$SET-1.jpg"
convert "$(pick art-close)" -sampling-factor 4:4:4 -quality 93 "$A/$SET-2.jpg"
convert "$(pick art-wide)" -sampling-factor 4:4:4 -quality 93 "$A/$SET-3.jpg"
convert "$(pick art-battle)" -sampling-factor 4:4:4 -quality 93 "$A/$SET-4.jpg"
convert "$(pick art-map)" -sampling-factor 4:4:4 -quality 93 "$A/$SET-5.jpg"
convert "$(pick art-quake)" -sampling-factor 4:4:4 -quality 93 "$A/$SET-power-1.jpg"
convert "$(pick art-mire)" -sampling-factor 4:4:4 -quality 93 "$A/$SET-power-2.jpg"
convert "$(pick art-mount)" -sampling-factor 4:4:4 -quality 93 "$A/$SET-power-3.jpg"
convert "$(pick art-tide)" -sampling-factor 4:4:4 -quality 93 "$A/$SET-power-4.jpg"
convert "$(pick art-hero)" -sampling-factor 4:4:4 -quality 93 "$A/$SET-power-5.jpg"
convert "$(pick art-call)" -sampling-factor 4:4:4 -quality 93 "$A/$SET-power-6.jpg"
C="$(pick art-clean)"
convert "$C" -sampling-factor 4:4:4 -quality 93 "$A/background.jpg"
FONT=games/groundswell/assets/fonts/Cinzel.ttf
convert -size 1800x420 xc:none -font "$FONT" -pointsize 220 -gravity center -fill '#2b2417' -stroke '#2b2417' -strokewidth 10 -annotate 0 'Groundswell' -fill '#ffe2a6' -stroke '#ffe2a6' -strokewidth 2 -annotate 0 'Groundswell' -trim +repage -bordercolor none -border 40 -resize 1600x "$A/logo.png"
shade() { convert -size "$1" gradient:'rgba(8,16,28,0.62)'-'rgba(8,16,28,0)' "$T/shade.png"; }
shade 1920x420
convert "$C" "$T/shade.png" -gravity north -composite \( "$A/logo.png" -resize 1100x \) -gravity north -geometry +0+60 -composite -sampling-factor 4:4:4 -quality 93 "$A/title.jpg"
# the cover: the whole height of the picture, cut to its shape
shade 1200x620
convert "$C" -gravity center -crop 720x1080+60+0 +repage -resize 1200x1800 "$T/shade.png" -gravity north -composite \( "$A/logo.png" -resize 1060x \) -gravity north -geometry +0+150 -composite -sampling-factor 4:4:4 -quality 93 "$A/cover.jpg"
convert "$C" -gravity center -crop 560x560-20-30 +repage -resize 512x512 "$A/icon.png"
cat > "$A/art.json" <<JSON
{
  "icon": "icon.png",
  "cover": "cover.jpg",
  "background": "background.jpg",
  "logo": "logo.png",
  "title": "title.jpg",
  "screenshots": [
    { "path": "$SET-1.jpg", "label": "A town by the shore: castles, tiled houses and the people at work in their fields" },
    { "path": "$SET-2.jpg", "label": "Close: the people of a homestead in a ring on their green, the wash on the line" },
    { "path": "$SET-4.jpg", "label": "The last battle: two peoples meet in ranks on a hill heaved up out of the sea" },
    { "path": "$SET-power-3.jpg", "label": "The Firemount: a mountain heaves up under a town and lava runs down it to the sea" },
    { "path": "$SET-power-4.jpg", "label": "The Great Tide: the sea over the low land" },
    { "path": "$SET-6.jpg", "label": "Long Valley and its winding spring-fed river" }
  ]
}
JSON
for old in $(grep -oE 'games/groundswell/art/[a-z0-9]+-((power-)?[1-6]|chart|snow|fen|landfall)\.jpg' README.md | cut -d/ -f3- | sort -u); do case "$old" in art/$SET-*) ;; *) rm -f "games/groundswell/$old" ;; esac; done
sed -i -E "s#games/groundswell/art/[a-z0-9]+-((power-)?[1-6]|chart|snow|fen|landfall)\.jpg#games/groundswell/art/$SET-\1.jpg#g" README.md
rm -rf "$T"
echo "art written to $A"
