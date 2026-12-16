#!/usr/bin/env bash
# The program survey (development): the native apps off the desktop under the GPU suite lock, then the dual carts
# through romdev, each with the staged boards, so every material the game draws is in programs/rainfield.txt.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
SDK=deps/cartwheel-sdk/linux-x64/tools/programs.mjs
TARGETS=native scripts/build.sh rainfield rainfield_auto >/dev/null
node deps/cartwheel-engine/tools/with-gpu-suite.mjs rainfield-programs node "$SDK" rainfield_auto --build build/native --frames 240 --scenes RAINFIELD_STAGE=lake,fill,leak,tremor,none
node deps/cartwheel-engine/tools/with-gpu-suite.mjs rainfield-programs node "$SDK" rainfield --build build/native
TARGETS=cart-wgpu scripts/build.sh rainfield rainfield_auto >/dev/null
node "$SDK" --carts rainfield_auto --frames 240 --scenes RAINFIELD_STAGE=lake,fill,leak,tremor,none
node "$SDK" --carts rainfield
TARGETS=cart-wgpu scripts/build.sh rainfield rainfield_auto >/dev/null
echo "survey done"
