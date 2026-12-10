# Working in rainfield

One game on [cartwheel-engine](https://github.com/monteslu/cartwheel-engine), built against the prebuilt engine SDKs
pinned in `scripts/deps.lock`, shipped as one dual GL + WebGPU cart (`build/cart-wgpu/carts/rainfield.wasc`).

| Path | What |
|---|---|
| `games/rainfield/src/sim.c` | the rules (no engine calls): the plot, the pieces, the water's flow, lakes, the spill, the stone weight and its settling, scoring |
| `games/rainfield/src/bot.c` | the newcomer bot: reads only what the screen shows (the hint, the footprint, leaks, the marked peaks) |
| `games/rainfield/src/view.c` | the 3D view: land and water heightfields, pieces, footprint, effects, the dome |
| `games/rainfield/src/main.c` | the app: shell, controls (pad, and touch and the mouse on every pointer slot), HUD, debug fields and commands (`stage`, `seed`, `water`, `where`) |
| `games/rainfield/src/sound.c` | every sound synthesised at load |
| `games/rainfield/shaders/rfwater.mjs` | the water's surface (one smooth sheet: tint by smoothed depth, ripples the same every way, a soft fresnel mirror of the dusk, the foam line along the shore) |
| `games/rainfield/shaders/rfland.mjs` | the ground, the cliffs and the hanging rock (moss, strata, caustics, the tremor's glow) |
| `games/rainfield/shaders/rfsky.mjs` | the dome: the dusk sky and the sea of cloud under the island |
| `games/rainfield/programs/rainfield.txt` | the program table; `scripts/survey.sh` refreshes it (native runs off the desktop, then the carts through romdev) |

Rules for changes: pad first, touch too (the touch buttons are drawn by the game, since the manifest declares no pad for the host to draw; `tests/rainfield-pointer.mjs` plays by pointer alone); prompts through `cartwheel/prompt.h`, no key names, no `key:` bindings; no strobe (flashes
swell and fade); no screen shake (the pad rumbles); every gate through romdev on GL and WebGPU; perf bar 8.33 ms a frame
on the Radeon 890M at 1080p.
