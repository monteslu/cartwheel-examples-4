#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
"${CC:-cc}" -std=c11 -O2 -Wall -Wextra -I games/crownfall/src tests/crownfall-rules.c games/crownfall/src/match.c -lm -o "$dir/rules"
"$dir/rules"
