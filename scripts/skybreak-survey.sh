#!/usr/bin/env bash
# Rebuild the paired Crownline height and light maps from USGS 3DEP.
# Optional argument is a directory containing USGS_1_n48w121.tif etc.
# Source tiles are temporary by default. Cart builds need no network.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
tiles=${1:-"$tmp"}
base=https://prd-tnm.s3.amazonaws.com/StagedProducts/Elevation/1/TIFF/historical
if (( $# == 0 )); then
  for tile in n48w121 n48w122 n49w121 n49w122; do
    day=20250813
    curl -fSsL --retry 3 "$base/$tile/USGS_1_${tile}_${day}.tif" -o "$tiles/USGS_1_$tile.tif"
  done
fi
(cd "$tiles" && sha256sum --check -) <<'SUMS'
08a13b1ccc881ba96b9f022fa953bffaa4b96cea306625bd40bc3edba2f6b14a  USGS_1_n48w121.tif
e283f3b4c0cb1c0040f548959cbb349c8b2225ab5c49c4cd1ca19e5ef555ed4c  USGS_1_n48w122.tif
55c7379c25b3d265c47a7d607c3b652d7c7240036b65a04baf7fa2158b15b8c4  USGS_1_n49w121.tif
039c05d6e1b0e73c35311ef19b6869b4cff7d96b668602524a016d955a100952  USGS_1_n49w122.tif
SUMS
export OMP_NUM_THREADS=${OMP_NUM_THREADS:-6}
cc -std=c11 -O3 -fopenmp -fno-math-errno "$root/scripts/skybreak-divide.c" \
  -lm -lpng -ltiff -o "$tmp/divide"
"$tmp/divide" "$tmp/divide.bin" "$tmp/divide.png" "$tiles"
mv "$tmp/divide.bin" "$tmp/divide.png" "$root/games/skybreak/assets/"
