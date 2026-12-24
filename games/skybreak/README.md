# Skybreak

![Ride beneath the first arch](art/chase.jpg)

Beat the rider in red to the checkered banner. The fastest winning time on each route is saved.
The first bend comes quickly. Try a few short taps to steer, then let go as the bike straightens.

| Route | Horizontal distance | Vertical drop | Gates |
| --- | ---: | ---: | ---: |
| Cloudspire | 450 m | 436 m | 9 |
| The Narrows | 630 m | 674 m | 13 |
| Saint Vertigo | 810 m | 940 m | 17 |

The speedometer includes vertical travel. The distance remaining and the gap to your rival
use forward progress along the course. Each descent has pitches steeper than 60 degrees.
The revised courses start with fresh records. Times from the original build do not carry over.

## Riding

Select a route with the directional pad or left stick. Follow the controller glyphs on the route screen.
Hold Ride to pedal and steer left or right to stay on the dirt. Brake before a tight bend.
The camera looks down the upcoming pitch. Watch the orange flags beyond the crest.
Grass eats speed. Ride too far over the edge and the camera follows you into the drop. You can retry immediately.

![An airborne gate bonus](art/gate.jpg)

Pass between the orange flags to chain speed boosts. Hop about six metres before a gate to
cross it in the air for a bigger boost. Steering has less effect while airborne. A missed gate
costs speed and resets the chain. Use Back to return to route selection or Retry after a loss.

![Ahead on the descent](art/descent.jpg)

## Build and test

Run these commands from the repository root.

```sh
scripts/fetch-deps.sh
scripts/build.sh skybreak
tests/skybreak-rules.sh
node tests/cart-art.mjs skybreak
```

Open `build/cart-wgpu/carts/skybreak.wasc` on a GL or WebGPU wasmcart host.
Run `node tests/skybreak-play.mjs` through the remote GPU pool for a romdev race replay on
both backends, a fall, a retry, route selection and a short WebGPU recording.
The input fixture comes from `tests/skybreak-rules.sh --inputs`. Rebuild the launcher gallery
with `scripts/skybreak-make-art.sh` after capturing the WebGPU run.

## How it works

The 60 Hz simulation and the 3D terrain share the same curve and elevation functions.
Cartwheel Engine and three.c draw the ridge, gates, viaducts, towers and rival in real time.
The handlebars are a responsive foreground illustration. The distant valley is an aerial
backdrop beneath banks of clouds placed in 3D. The closer trees use crossed foliage planes.

The cockpit, landscape and textures were generated with OpenAI image generation.
The dust uses the soft particle from Trash Kingdoms. The tire and wind loop was generated with Sound.
Lato Black Italic ships under the [SIL Open Font License](assets/fonts/LICENSE).
