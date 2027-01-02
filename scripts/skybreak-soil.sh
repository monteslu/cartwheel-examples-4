#!/usr/bin/env bash
# Rebuild the trail material maps from Poly Haven's CC0 scans.
# Rocky Trail 02 by Amal Kumar, the other three by Rob Tuytel.
# Requires curl, ImageMagick 7 and Basis Universal 1.16.3.
set -euo pipefail
out=$(cd "$(dirname "$0")/../games/skybreak/assets" && pwd)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
cd "$work"
cat >SHA256SUMS <<'EOF'
2eb11d2282c78126dff97697ae87a35ac5c1e2b7a3aa0b1c67473a0ae0621d03  aerial_grass_rock_ao_2k.jpg
1a2ddfa4652adbe00447b940c40019d46f4b88245bc1b341cdf622c2110b7bc5  aerial_grass_rock_diff_2k.jpg
402db9334208ac6b505e4aa955ee9564d04073e5507b49adfc84282c26181dc8  aerial_grass_rock_disp_2k.jpg
68999a139ebefce85208a03fa4363f2da529f9c029bc95b2729d728ec99935bb  grass_path_2_ao_1k.jpg
7f30b163739435c11f500f3818c7bb4922bab5f2734cc9ba6dd36817f0c9a8ab  grass_path_2_diff_1k.jpg
259e38a84e4f715c81eed5ed7d675001a8580e3a4dbe03499e6892269ba38ebb  grass_path_2_disp_1k.jpg
f25e25bc2f91164043b283358428a1524c374f772571f20d3a6b5daba95e96f5  red_dirt_mud_01_ao_1k.jpg
c3ac7c922bb5a8e390294b8097e61b882a15113b751c12395c526813d173882e  red_dirt_mud_01_diff_1k.jpg
87776a74ef0fed833efafdc6db8d7927f3f6ca60d066820c2ff3de64bed2d527  red_dirt_mud_01_disp_1k.jpg
55375998b189710b1f980fcbd85fee623350a362136b5b5060ce9acc7eac8570  rocky_trail_02_ao_2k.jpg
d755ac6c70729afce6bb78b9a265d16bdf599ece64f4f079d681433e77bb24a9  rocky_trail_02_diff_2k.jpg
9c97808021d2a764c417d4a08f1bd2e8599dd4b560df9e1217eacca5148ccd7a  rocky_trail_02_disp_2k.jpg
EOF
pack() {
  local id=$1 size=$2 name=$3 source map
  source="https://dl.polyhaven.org/file/ph-assets/Textures/jpg/$size/$id"
  for map in diff ao disp; do
    local file=${id}_${map}_${size}.jpg
    curl -fsSL --retry 2 --max-time 90 \
      -A 'Skybreak/1.0 (https://github.com/monteslu/cartwheel-examples-4 material authoring)' \
      -o "$file" "$source/$file"
    grep -F "  $file" SHA256SUMS | sha256sum -c -
  done
  # Preserve the measured height in alpha. Keep only the near-field
  # occlusion in the colour channels. Skybreak computes slope and sun at
  # draw time so the same material works on either side of a ridge.
  magick "${id}_diff_${size}.jpg" \
    \( "${id}_ao_${size}.jpg" -channel RGB -evaluate Multiply .36 -evaluate Add 64% +channel \) \
    -compose Multiply -composite \
    \( "${id}_disp_${size}.jpg" -colorspace Gray -alpha off \) \
    -compose CopyOpacity -composite -strip -depth 8 "PNG32:$name.png"
  "${BASISU:-basisu}" -ktx2 -uastc -uastc_level 3 -max_threads 4 \
    -mipmap -mip_srgb -file "$name.png" -output_file "$name.ktx2"
  cp "$name.ktx2" "$out/$name.ktx2"
}
pack rocky_trail_02 2k gravel
pack grass_path_2 1k fringe
pack red_dirt_mud_01 1k scree
pack aerial_grass_rock 2k alpine
