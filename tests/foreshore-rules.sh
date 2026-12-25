#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
bin=$(mktemp)
trap 'rm -f "$bin"' EXIT
src=games/foreshore/src
cc -std=c11 -O2 -I"$src" tests/foreshore-rules.c "$src/race.c" -lm -o "$bin"
"$bin" "$@"
