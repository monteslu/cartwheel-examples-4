# Crownfall

![A charged strike opens a breach](art/impact.jpg)

The opening view rises over the four towers and settles before play starts.
Take the red shield in the upper left for your first solo game. The opening serve comes to you.
Hold Catch before it arrives, then follow the dotted line as you aim for the gold wall below.
A strike through a breach can knock out a ruler while most of their castle is still standing.

| Pad | Action |
|---|---|
| Left or right on the stick or d-pad | Ride the shield rail around the corner |
| Bottom face button | Start, hold to catch, release to strike |
| Up or down while holding | Aim the charged shot |
| Left face button | Fire a bolt at the keep marked in your color |
| Start | Pause |

A catch lasts up to three seconds and needs seven seconds to recharge. Strike with the end
of the shield to change the angle of a normal return. Every third return earns a bolt.
You can bank two. When only two rulers remain, every third return also punches through stone.

### Chase the reward or stay on defense?

![A curse and a wide shield head toward different points on Ember’s rail](art/runes.jpg)

Each keep has 12 marked stones. Break one and its rune flies toward a fixed point on your
rail. Slide into its ring to collect it. Leave the ring empty to let a curse pass. A rune
can slip by while you are busy defending your ruler.

| Rune | Effect |
|---|---|
| Green plus | Widen your shield for 12 seconds |
| Blue bricks | Restore up to four missing stones. A full wall grants a wider shield instead |
| Yellow bolt | Refill both bolt slots |
| Purple double slash | Recharge Catch and power up the next two ordinary returns |
| Pink minus | Shrink your shield for eight seconds |
| Orange flame | Disable Catch and bolt theft for 4.5 seconds. You can still deflect the star and block bolts |

### Block or steal

![Ember fires across the court toward Azure’s shield](art/bolt.jpg)

Move around the bend to change the target. Fire when the defender leaves a gap.
Bolts travel in a straight line. Cover the **BLOCK** ring to stop a bolt. Tap Catch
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
node tests/cart-art.mjs crownfall
```

The cart is `build/cart-wgpu/carts/crownfall.wasc`. On a GPU test host with romdev on port 7331,
run `node tests/crownfall-pad.mjs` to start solo, catch, aim, break the wall and bring in
three more pads on both renderers. Run `scripts/crownfall-make-art.sh` with ImageMagick
to refresh the launcher screenshots from that run. Rebuild to embed them.

## Rendering

[arena.c](src/arena.c) builds the 3D court, towers, walls, shields, ball and flying rubble
as indexed meshes. A perspective camera projects the 2D match coordinates onto the court.
The title portraits, prompts, aiming guide, rune symbols, sparks and score remain 2D.
The court texture covers the floor once. Contact shadows and the glow of the moving ball
are calculated on the floor mesh. Every stone has its own crop of the masonry texture.

The romdev check also verifies that the 3D scene pass runs on both backends, the mesh
buffers stay within capacity and no draw is skipped for a missing program.
The shader tables in `programs/` come from the engine SDK's `tools/programs.mjs`.

## Credits

The [Godot example](https://github.com/wasmcart/wasmcart-godot-examples) inspired the four-corner
gameplay. Crownfall uses a new C simulation and a 3D arena at 1920 × 1080.
The court, rulers, blocks, shields and wordmark were generated for this game with OpenAI ImageGen.
The original score and sound effects come from [score.py](assets-src/score.py) and the particle
light from [forge.py](assets-src/forge.py). The scripts use NumPy, FFmpeg and Pillow.
Cinzel is bundled under the [SIL Open Font License](assets/fonts/Cinzel-OFL.txt).
