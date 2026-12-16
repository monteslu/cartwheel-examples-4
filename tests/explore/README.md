# Replay checks

After `scripts/build.sh`, run `node tests/explore.mjs` from the project root. Add
`--romdev` for the two GPU paths. Each plan starts with a fresh process and searches
a bounded set of pad actions. A new directory under `out/gate/` holds the trials,
the reduced `replay.json`, the report and the simulation traces. The native test
compares every frame with a second run. It also changes the host seed in Groundswell
and checks that the rules hash changes. The Cut has its own fixed seed.

The v0.2.0 reference runs used the v0.130.0 engine. Each reduced route contained
four input events. The hash in the table is the game's rules hash at the end of
the replay. Native simulation and the GL and WebGPU carts agreed on both.

| Plan | Host frame | Game tick | Game seed | Objective reached | Rules hash |
|---|---:|---:|---:|---|---:|
| Rainfield | 174 | 144 | 7301 | 1.02237 units delivered | 925888397 |
| Groundswell | 210 | 180 | 42 | 45 points shaped | 2397717784 |

To investigate a change, compare the native traces at the first differing frame.
For changes to the rules, also run `tests/water.sh` and the campaign and balance
checks in the main README. The v0.1.0 campaign baseline used four played and two
idle runs per world. The newcomer won 63 of 80 matches and idle won none. With v0.2.0 the newcomer won 66 and idle still won none. Both
Rainfield bots' ten-level balance tables were unchanged across the upgrade on
the same 200 seeds.
