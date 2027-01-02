#!/usr/bin/env bash
# Crownline in the last hour of sunlight. Terrain uses skybreak-survey.sh.
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
export OMP_NUM_THREADS=${OMP_NUM_THREADS:-6}
cc -std=c11 -O3 -fopenmp -fno-math-errno -DSKYBREAK_LOW_SUN \
    scripts/skybreak-cumulus.c -lm -lpng -o "$tmp/cumulus"
"$tmp/cumulus" "$tmp/sundown.png" "$tmp/sunlight.bin"
mv "$tmp/sundown.png" "$tmp/sunlight.bin" games/skybreak/assets/
