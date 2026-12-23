#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
"${CC:-cc}" -std=c11 -O2 -Wall -Wextra -I games/trashkingdoms/src tests/trashkingdoms-rules.c games/trashkingdoms/src/campaign.c -lm -o "$dir/rules"
"$dir/rules"
