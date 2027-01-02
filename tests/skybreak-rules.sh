#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
"${CC:-cc}" -std=c11 -O2 -Wall -Wextra -I games/skybreak/src tests/skybreak-ride.c games/skybreak/src/ride.c -lm -o "$dir/rules"
if (( $# == 0 )); then
  "${CC:-cc}" -std=c11 -O2 -Wall -Wextra tests/skybreak-parcels.c -lm -o "$dir/parcels"
  "$dir/parcels"
  "${CC:-cc}" -std=c11 -O2 -Wall -Wextra tests/skybreak-flowers.c -lm -o "$dir/flowers"
  "$dir/flowers"
  "${CC:-cc}" -std=c11 -O2 -Wall -Wextra tests/skybreak-reel.c -lm -o "$dir/reel"
  "$dir/reel"
  node scripts/skybreak-courts.mjs --check
fi
"$dir/rules" "$@"
