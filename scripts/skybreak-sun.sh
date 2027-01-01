#!/usr/bin/env bash
# Crownline in the last hour of sunlight. Generate the new lighting
# without replacing or moving the geometry shared by both times of day.
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
assets=games/skybreak/assets
export OMP_NUM_THREADS=${OMP_NUM_THREADS:-6}
for part in divide cumulus; do
  cc -std=c11 -O3 -fopenmp -fno-math-errno -DSKYBREAK_LOW_SUN \
    "scripts/skybreak-$part.c" -lm -lpng -o "$tmp/$part"
done
"$tmp/divide" "$tmp/heights.bin" "$tmp/alpenglow.png"
cmp "$tmp/heights.bin" "$assets/divide.bin"
"$tmp/cumulus" "$tmp/sundown.png" "$tmp/sunlight.bin"
mv "$tmp/alpenglow.png" "$tmp/sundown.png" "$tmp/sunlight.bin" "$assets/"
