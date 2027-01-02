#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
# Use the cartridge's math library to record the full descent. Small
# libm differences move a tyre off its line over ~10,000 steps. The
# native test still steers its own bike and verifies the same rules.
if [[ "${1:-}" == --enduro || "${1:-}" == --four-cross || "${1:-}" == --joker || "${1:-}" == --no-hander ]]; then
  "${WASI_CC:-deps/cartwheel-sdk/cart-wgpu/deps/wasi-sdk/bin/clang}" --target=wasm32-wasip1 \
    -std=c11 -O3 -msimd128 -fno-vectorize -ffp-contract=off -fno-fast-math \
    -I games/skybreak/src tests/skybreak-ride.c games/skybreak/src/ride.c -lm \
    -Wl,-z,stack-size=1048576 -o "$dir/rules.wasm"
  node --no-warnings=ExperimentalWarning --input-type=module - "$dir/rules.wasm" "$1" <<'END'
import { WASI } from 'node:wasi';
import { readFileSync } from 'node:fs';
const path = process.argv[2];
const wasi = new WASI({ version: 'preview1', args: [path, process.argv[3]] });
const { instance } = await WebAssembly.instantiate(readFileSync(path), wasi.getImportObject());
process.exitCode = wasi.start(instance);
END
  exit
fi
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
