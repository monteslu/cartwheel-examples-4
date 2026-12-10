# rainfield (working name)

A puzzle game on [cartwheel-engine](https://github.com/monteslu/cartwheel-engine): a plot of moss and slate floats in a
dusk sky, and the rain is coming. Shape the land with falling pieces so the rain pools into lakes instead of spilling
off the edge into the clouds.

- **Stone** lifts every cell it lands on by one. Wall the rim and the rain stays.
- **Carve** lowers every cell it lands on by one.
- **Rain clouds** pour where you drop them; the rain itself falls anywhere.
- **Embers** boil a whole lake away in a column of steam: that is where the points are, and every lake boiled wins
  back part of the spill.
- **Breakers** punch a hole through the island. Water drains through holes, and the hint line says so. A stone dropped
  on a hole mends it.
- **Frost** freezes a lake for a while; ice cannot leak.
- **Calm** clears the whole field and empties the spill; the next stones in the queue are for the new rim, and the rain
  holds off while you build it. You start with one, and a level with five lakes at once earns another.

Rain clouds and breakers keep to the clock (a few seconds apart, closer each level), so quick hands earn more stone
between them, not more water. Water that leaves the island fills the **spill**; when it is full the game is over. Every stone adds to the
**stone weight**; past what the island can bear, the highest peaks glow and settle a few seconds later (carve or
break them first and they hold). The multiplier is shown with what makes it: the lakes you hold, the level, the
moonlilies that open on deep lakes, and the veil of light that hangs over the island when the lakes are big.

Every piece shows exactly where it will land on the island, the next pieces are shown whole, leaks glow on the rim
and pour over it, and a hint line says what to do next.

## Screenshots

<p align="center"><img src="games/rainfield/art/cover.jpg" alt="rainfield: the island over the sea of cloud at dusk" width="300"></p>

| | |
|---|---|
| ![A minute in: the rim walled with stone and the first lake held](games/rainfield/art/shot-1.jpg) | ![A walled lake with a moonlily on it and an ember falling](games/rainfield/art/shot-2.jpg) |
| A minute in: the rim walled with stone and the first lake held | A walled lake with a moonlily, the veil of light behind the island, an ember falling |
| ![The ember lands: the lake boils away in steam](games/rainfield/art/shot-3.jpg) | ![A rain cloud over its four landing cells](games/rainfield/art/shot-4.jpg) |
| The ember lands: the lake boils away in steam | A rain cloud over its four landing cells, inside the walls |

## Controls

Pad first: the d-pad or the left stick moves the piece (up is away from the camera), the left and right face
buttons turn it, the bottom one drops it, the top one calms the field, the shoulders turn the view. The keyboard
plays as pad 0 on every wasmcart host.

Touch and the mouse: tap a cell to put the piece there and drop it, or drag to move it without dropping; the turn, drop
and calm buttons at the bottom right show once a finger or the mouse is used. Any finger works, not only the first.

## Build

```
scripts/fetch-deps.sh          # the pinned engine SDKs (scripts/deps.lock)
scripts/build.sh               # build/native and build/cart-wgpu (the dual GL + WebGPU cart)
```

The cart is `build/cart-wgpu/carts/rainfield.wasc`; `rainfield_auto.wasc` plays itself.

## Tests

| Command | Does |
|---|---|
| `node tests/rainfield-rules.mjs` | the rules with no GPU: a newcomer bot finishes level 1, the start is forgiving, every tremor is telegraphed, and the newcomer and a competent bot play levels 1 to 10 on 200 seeds each with no spike in the losses (the table goes to `out/balance.md`); each with a control that must fail |
| `node tests/gate.mjs --gates-file rainfield-gates.json` | the cart on romdev, GL and WebGPU |
| `node tests/rainfield-pointer.mjs` | a game played by pointer alone on romdev, GL and WebGPU: a tap, a drag and the three buttons, each through another pointer slot (the mouse and four fingers); the control (`RAINFIELD_TOUCH=off`) must fail every step |
| `node tests/cart-smoke.mjs rainfield` | a short headless run of the cart |
| `node tests/cart-art.mjs rainfield` | the launcher art |
| `node tests/check-no-keys.mjs` | the game binds and names no keys |

## Licence

Font: Cinzel (SIL Open Font Licence, `games/rainfield/assets/fonts/Cinzel-OFL.txt`).
Sound and music are synthesised by the game at load.
