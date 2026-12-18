#!/usr/bin/env bash
# rainfield's launcher art from the cart itself, through romdev (scripts/look.mjs): the screenshots with the HUD, the
# title, background and cover without it, the icon cut from the island, the logo set in the game's font.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
A=games/rainfield/art
T=out/rainfield-art
mkdir -p "$T" "$A"
CART=build/cart-wgpu/carts/rainfield.wasc
AUTO=build/cart-wgpu/carts/rainfield_auto.wasc
node scripts/look.mjs "$AUTO" "$T/play" 3000 >/dev/null
node scripts/look.mjs "$CART" "$T/lake" 300,475 --wait 240 --cmd "env RAINFIELD_COURSE=0" --cmd "stage lake" >/dev/null
node scripts/look.mjs "$CART" "$T/fill" 300 --wait 240 --cmd "env RAINFIELD_COURSE=0" --cmd "stage fill" >/dev/null
node scripts/look.mjs "$CART" "$T/clean" 300 --wait 240 --cmd "env RAINFIELD_NO_HUD=1" --cmd "env RAINFIELD_COURSE=0" --cmd "stage lake" >/dev/null
node tests/rainfield-cistern.mjs
convert out/gate/cistern/cut-webgpu.png -quality 90 "$A/cistern.jpg"
convert "$T/play-03000.png" -quality 90 "$A/shot-1.jpg"
convert "$T/lake-00300.png" -quality 90 "$A/shot-2.jpg"
convert "$T/lake-00475.png" -quality 90 "$A/shot-3.jpg"
convert "$T/fill-00300.png" -quality 90 "$A/shot-4.jpg"
convert "$T/clean-00300.png" -quality 90 "$A/background.jpg"
FONT=games/rainfield/assets/fonts/Cinzel.ttf
# the outline under the letters, never over them (a stroke on the fill eats the font's thin strokes)
convert -size 1800x420 xc:none -font "$FONT" -pointsize 240 -gravity center -fill '#3a2440' -stroke '#3a2440' -strokewidth 10 -annotate 0 'rainfield' -fill '#ffd9a8' -stroke '#ffd9a8' -strokewidth 2 -annotate 0 'rainfield' -trim +repage -bordercolor none -border 40 -resize 1600x "$A/logo.png"
convert "$T/clean-00300.png" \( "$A/logo.png" -resize 1100x \) -gravity north -geometry +0+60 -composite -quality 90 "$A/title.jpg"
# the cover: the whole table (never a crop), the logo over it, on the dusk
convert -size 1200x1800 gradient:'#2a2048'-'#140f26' \( "$T/clean-00300.png" -resize 1200x \) -gravity center -geometry +0+60 -composite \( "$A/logo.png" -resize 1000x \) -gravity north -geometry +0+210 -composite -quality 90 "$A/cover.jpg"
convert "$T/clean-00300.png" -gravity center -crop 620x620+0+0 +repage -resize 512x512 "$A/icon.png"
cat > "$A/art.json" <<'JSON'
{
  "icon": "icon.png",
  "cover": "cover.jpg",
  "background": "background.jpg",
  "logo": "logo.png",
  "title": "title.jpg",
  "screenshots": [
    { "path": "cistern.jpg", "label": "The Cut, with water flowing from the spring to the gold cistern" },
    { "path": "shot-1.jpg", "label": "The rim taking shape and a hole draining the island, the next stone shown whole in the corner" },
    { "path": "shot-2.jpg", "label": "A walled lake with a moonlily on it and an ember falling, its landing cell lit on the water" },
    { "path": "shot-3.jpg", "label": "The ember lands: the whole lake boils away in steam and the score jumps" },
    { "path": "shot-4.jpg", "label": "A rain cloud over its four landing cells, inside the walls" }
  ]
}
JSON
rm -rf "$T"
echo "art written to $A"
