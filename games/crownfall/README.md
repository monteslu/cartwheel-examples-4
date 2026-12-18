# Crownfall

![The four champions](art/title.jpg)

The opening view rises over the four towers and settles before play starts.
Take the red shield in the upper left for your first solo game. The opening serve comes to you.
Hold Catch before it arrives, then follow the dotted line as you aim for the gold wall below.
A strike through a breach can knock out a ruler while most of their castle is still standing.

| Pad | Action |
|---|---|
| Left or right on the stick or d-pad | Ride the shield rail around the corner |
| Bottom face button | Start, hold to catch, release to strike |
| Up or down while holding | Aim the charged shot |
| Left face button | Fire a rocket at the keep marked in your color |
| Start | Pause |

A catch lasts up to three seconds and needs seven seconds to recharge.
Your pad gives a short pulse with one second left and a stronger one with half a second left.
Release before the aiming ring runs out to choose the instant of your strike.

Strike with the end
of the shield to change the angle of a normal return. Every third return earns a rocket.
You can bank two. When only two rulers remain, every third return also punches through stone.

### Chase the reward or stay on defense?

![A Molotov flies toward Amber](art/siege.jpg)

Each keep has 13 marked stones. Break one and its pickup flies to a ring on your rail.
Slide into the ring for a reward. Leave it empty for the pink minus.

| Pickup | Effect |
|---|---|
| Green plus | Widen your shield for 12 seconds |
| Blue tower | Restore up to four missing stones. A full wall grants a wider shield instead |
| Rocket | Refill both rocket slots |
| Purple swords | Recharge Catch and power up the next two ordinary returns |
| Pink minus | Shrink your shield for eight seconds |
| Burning bottle | Throw a Molotov back at the source keep. If it has fallen, aim at a living rival |
| Rainbow sphere | Fire a second ball from your shield for ten seconds |

Block a Molotov to save the wall. Your shield burns for 4.5 seconds, disabling Catch and
rocket theft. Let it pass and it can break one stone or knock out an exposed ruler.

![A rainbow ball rebounds from Amber’s wall](art/rainbow.jpg)

The second ball bounces off shields, breaks stones and can win the round. Its white ring
shows how long it has left. Catch still controls the original ball. Another rainbow pickup
launches a fresh ten-second ball. A brass bumper takes the place of each fallen keep.

### Block or steal

![Ember fires across the court toward Azure’s shield](art/bolt.jpg)

Move around the bend to change the target. Fire when the defender leaves a gap.
Rockets travel in a straight line. Cover the **BLOCK** ring to stop a rocket. Tap Catch
in the last fifth of a second before contact to bank it if you have room.

Move or use an action on another pad to join. Empty seats belong to CPUs. They react faster,
look further ahead and aim better each round. Walls only break on impact. Your shield lasts
as long as your ruler does. Once all human rulers fall, press Catch
to fast-forward. The last survivor earns a crown. First to three wins. A rematch resets CPU difficulty.

## Build and test

From the repository root, run the following commands.

```sh
scripts/fetch-deps.sh
scripts/build.sh crownfall
tests/crownfall-rules.sh
node tests/crownfall-hold.mjs
node tests/cart-art.mjs crownfall
```

The cart is `build/cart-wgpu/carts/crownfall.wasc`. On a GPU test host with romdev on port 7331,
run `node tests/crownfall-pad.mjs` to start solo, catch, aim, break the wall and bring in
three more pads on both renderers. Run `node tests/crownfall-rainbow.mjs` to replay the
second ball pickup and `node tests/crownfall-art.mjs` to capture the launcher poses.
Run `scripts/crownfall-make-art.sh` with ImageMagick to format those captures, then rebuild to embed them.

## Rendering

[arena.c](src/arena.c) builds the 3D court, towers, walls, shields, ball and flying rubble
as indexed meshes. A perspective camera projects the 2D match coordinates onto the court.
[champions.c](src/champions.c) builds the armor, horns, wings, antlers, sun crest and
pickups in one lit mesh. The camera frames the same models for the title and cover.
Cartwheel’s physical materials give the curved helmets and shoulder plates a clear coat.
[The enamel shader](shaders/enamel.mjs) adds reflections that move as the knights turn.
A directional light casts shadows across the court. Three smaller lights follow the ball,
the rainbow ball and impacts. The sky supplies the reflections on the polished floor.
The renderer adds ambient occlusion, bloom and short glints on the brightest highlights.
The prompts, aiming guide, sparks and score use Cartwheel’s 2D renderer.

The romdev check also verifies that the 3D scene pass runs on both backends, the mesh
buffers stay within capacity and no draw is skipped for a missing program.
Run `node tests/crownfall-perf.mjs` to time the title and first rally.
The shader tables in `programs/` come from the engine SDK's `tools/programs.mjs`.

### Check the release warnings

The native hold test follows the first catch in all four corners. It also releases on
each warning tick to check that a player who already fired gets no pulse. Run
`node tests/crownfall-hold.mjs --romdev` on a GPU test host for GL and WebGPU.

For an independent search, use a sibling Cartwheel Engine v0.227.0 source checkout
with its dependencies installed. This separate CPU target uses the game sources
and assets without the renderer's custom shader tables. The cart still uses the pinned SDK.
Run from the repository root with a fresh output directory.

```sh
cmake -S ../cartwheel-engine -B build/cue -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCW_ENGINE_ONLY=ON -DCW_PROJECT_DIR="$PWD/tests/explore"
cmake --build build/cue --target crownfall -j4
node ../cartwheel-engine/tools/explore.mjs tests/explore/crownfall.json out/gate/cue-search
```

The plan reads the motor duration through `cw.rumble[4]`. With the first press at
frame 40, look for a 55 ms pulse at frame 301, an 80 ms pulse at 331 and
automatic release at 361.

## Credits

The [Godot example](https://github.com/wasmcart/wasmcart-godot-examples) inspired the four-corner
gameplay. Crownfall uses a new C simulation and a 3D arena at 1920 × 1080.
The launcher artwork comes from romdev captures of the game. The wordmark uses Cinzel.
The original score and sound effects come from [score.py](assets-src/score.py) and the particle
light from [forge.py](assets-src/forge.py). The scripts use NumPy, FFmpeg and Pillow.
Cinzel is bundled under the [SIL Open Font License](assets/fonts/Cinzel-OFL.txt).
