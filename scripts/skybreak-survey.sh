#!/usr/bin/env bash
# Rebuild the paired Crownline height and light maps from USGS 3DEP.
# Optional argument is a directory containing USGS_1_n47w122.tif etc.
# Source tiles are temporary by default. Cart builds need no network.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
tiles=${1:-"$tmp"}
base=https://prd-tnm.s3.amazonaws.com/StagedProducts/Elevation/1/TIFF/historical
if (( $# == 0 )); then
  for tile in n47w122 n47w123 n48w122 n48w123; do
    day=20250813
    if [[ $tile == n48w123 ]]; then day=20261021; fi
    curl -fSsL --retry 3 "$base/$tile/USGS_1_${tile}_${day}.tif" -o "$tiles/USGS_1_$tile.tif"
  done
fi
(cd "$tiles" && sha256sum --check -) <<'SUMS'
e283f3b4c0cb1c0040f548959cbb349c8b2225ab5c49c4cd1ca19e5ef555ed4c  USGS_1_n48w122.tif
5e263027fdbc2aa4f2f603265747be30daaec2a968f161bebe769e71e71d8b94  USGS_1_n48w123.tif
4aa4673c9cfc33139c020462c06700c5b7fb2bfd7e4c2cbb39c2287a5a98df3e  USGS_1_n47w122.tif
ccae8dc53130bc0aaca2dddf0975e234fbd7264cdcc4dea279d2aa47d730eca6  USGS_1_n47w123.tif
SUMS
export OMP_NUM_THREADS=${OMP_NUM_THREADS:-6}
cc -std=c11 -O3 -fopenmp -fno-math-errno "$root/scripts/skybreak-divide.c" \
  -lm -lpng -ltiff -o "$tmp/divide"
"$tmp/divide" "$tmp/divide.bin" "$tmp/divide.png" "$tiles"
mv "$tmp/divide.bin" "$tmp/divide.png" "$root/games/skybreak/assets/"
