# Skybreak

![Ride beneath the first arch](art/chase.jpg)

Beat the rider in red to the checkered banner. The fastest winning time on each route is saved.
The first bend comes quickly. Try a few short taps to steer, then let go as the bike straightens.

| Route | Horizontal distance | Vertical drop | Gates | Required jumps |
| --- | ---: | ---: | ---: | ---: |
| Cloudspire | 1,080 m | 2,700 m | 23 | 8 |
| The Narrows | 1,800 m | 5,400 m | 39 | 16 |
| Saint Vertigo | 2,700 m | 10,800 m | 59 | 30 |
| Tidefall | 1,350 m | 3,600 m | 29 | 11 |
| Red Cathedral | 1,620 m | 5,940 m | 35 | 16 |
| Icefall | 2,160 m | 9,900 m | 47 | 25 |

The top right counter measures the vertical drop still ahead. The gap to your rival and the
progress bar track horizontal distance. The speedometer includes vertical travel, so expect
arcade speeds of hundreds of kilometres per hour on the steepest pitches.

Cloudspire starts at sunrise above a glacial river. The Narrows follows an autumn lake
at sunset. Saint Vertigo looks down through cloud banks onto a river town.
Tidefall sweeps around a tropical bay dotted with lighthouses. Red Cathedral threads
short turns past sandstone arches. Icefall drops beneath a cable car line into a glacial valley.

![The Narrows in autumn](art/ember.jpg)

![Dropping through the suspended districts](art/orbit.jpg)

Adding the three new routes preserves your times on the first three.

## Riding

Select a route with the directional pad or left stick. Follow the controller glyphs on the route screen.
Hold Ride to pedal and steer left or right to stay on the dirt. Brake before a tight bend.
Watch the flags beyond the crest and line up early. Some stretches on Saint Vertigo
narrow to just 1.16 metres across.
Grass eats speed. Ride too far over the edge and the camera follows you into the drop. You can retry immediately.

**Red flags mark a washout.** Keep pedalling. Follow the yellow arrows and jump when
the cue appears. Clear the mint landing line, then straighten up before the next ledge.
Jump too early and you can land in the gap. If you see MORE SPEED, pedalling gives you
a longer jump.

![The takeoff cue at the first washout](art/approach.jpg)

![Crossing the first gap](art/gate.jpg)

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
both backends, a missed jump, a fall, a retry, route selection and a short WebGPU recording.
Use `node tests/skybreak-play.mjs --maps` to check the three new routes on both backends.
Use `node tests/skybreak-play.mjs --vertigo` for the longest route on WebGPU. The two
input fixtures come from `tests/skybreak-rules.sh --inputs` and
`tests/skybreak-rules.sh --inputs 2`. Rebuild the launcher gallery
with `scripts/skybreak-make-art.sh` after capturing the WebGPU run. For art iteration,
`node tests/skybreak-play.mjs webgpu --gallery` skips the full race replay.

## How it works

The 60 Hz simulation and the 3D terrain share the same curve and elevation functions.
Cartwheel Engine and three.c draw the ridge, gates, viaducts, towers, balloons and rival in real time.
The handlebars are a responsive foreground illustration. Each valley uses its own aerial
backdrop beneath banks of clouds placed in 3D. Crossed foliage planes give the pines depth,
and the wildflowers follow the slope. The cliff faces and broken trail ends share the same
granite material. Tilted terraced cities surround the ridge. The renderer groups static geometry by height so distant stretches can be skipped.

The cockpit, landscape and textures were generated with OpenAI image generation.
The dust uses the soft particle from Trash Kingdoms. The tire and wind loop was generated with Sound.
Lato Black Italic ships under the [SIL Open Font License](assets/fonts/LICENSE).
