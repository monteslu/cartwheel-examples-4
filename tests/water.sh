#!/usr/bin/env bash
# Both games' water objectives, without a host or GPU.
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cc -O2 -std=c11 -Wall -Igames/rainfield/src tests/rainfield-courses.c games/rainfield/src/sim.c -lm -o "$tmp/courses"
cc -O2 -std=c11 -Wall -Igames/groundswell/src tests/groundswell-rivers.c games/groundswell/src/{worlds,sim,battle,powers,god}.c -lm -o "$tmp/rivers"
"$tmp/courses"
"$tmp/rivers"
