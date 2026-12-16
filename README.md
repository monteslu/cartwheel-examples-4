# cartwheel-examples-4

Two games built with [cartwheel-engine](https://github.com/monteslu/cartwheel-engine), a 2D and 3D game engine in C,
one directory each under `games/`:

- [Groundswell](#groundswell): a god game for one player. Shape the land and your people settle it.
- [rainfield](#rainfield-working-name): a puzzle game. Shape a floating island so the rain pools into lakes.

Each ships as one [wasmcart](https://github.com/wasmcart/wasmcart) cart (`groundswell.wasc`, `rainfield.wasc`): the
same file runs on WebGPU where a host has it and on GL where it does not. Both are played on a pad; rainfield also
plays by touch and the mouse.

## Groundswell

A god game for one player, on [cartwheel-engine](https://github.com/monteslu/cartwheel-engine). You never give
anyone an order. You raise and lower the land, and your people find the flat ground you make, settle it, till its
fields, and spread. Plant the rally flag and they come to it. Across the sea another god is doing the same for its own
people, and the world is not big enough for both.

![A town by the shore: castles, tiled houses and people at work in their fields](games/groundswell/art/south-1.jpg)

| | |
|---|---|
| ![Close: the people of a homestead dance on their green](games/groundswell/art/south-2.jpg) | ![Wide: the whole shore and its villages](games/groundswell/art/south-3.jpg) |
| ![The last battle: two peoples meet in ranks on the hill in the middle of the world](games/groundswell/art/south-4.jpg) | ![The small map with the focus on it: its cursor and the frame the view will go to](games/groundswell/art/south-5.jpg) |

| | |
|---|---|
| ![The Firemount: lava runs down a new mountain to the sea, and the woods burn](games/groundswell/art/south-power-3.jpg) | ![The Great Tide: the sea comes in over the low land and its homes](games/groundswell/art/south-power-4.jpg) |
| ![The Landbreak: the ground torn open under a town](games/groundswell/art/south-power-1.jpg) | ![The Mire: homes going under in a bog](games/groundswell/art/south-power-2.jpg) |
| ![The Champion: one of the enemy made a hero, sword alight, at a castle gate](games/groundswell/art/south-power-5.jpg) | ![The Call: the hill at the heart of the sea heaves up early](games/groundswell/art/south-power-6.jpg) |

It ships as one cart, `groundswell.wasc`: the same file runs on WebGPU where a host has it and on GL where it does
not. It is played on a pad (a touch host draws one on screen).

### Playing

| Pad | |
|---|---|
| d-pad or left stick | move the cursor (the view follows near the edges) |
| A (hold) | raise the land, up to three levels a press |
| B (hold) | lower the land |
| X | goes round: the bottom bar (what your people should do, the powers, the rally flag, the Level tool), then the small map, then the land again; B comes back from either |
| Y | jump to the next place that matters (the flag, your leader, a battle, your homes) |
| left shoulder, right shoulder | step the view out and in: close, normal, wide |
| start | pause |

The small map at the bottom right, just over the bar, shows the whole world as you shape it: land and sea, your homes and people in blue, the
rival's in red, the hill once it is called, and a frame round what you see now. It is the quick way to anywhere: X
twice puts the focus on it, the stick runs its cursor across the world in about a second (a gold frame shows what you
will see from there), and A takes the view there at once and gives you the land again. A tap or a click on it goes
straight there.

Your people settle flat ground. The flat tiles round a home at its own height are its fields, and the more fields a
home has, the bigger it grows: a camp, a lodge, a homestead, a hall, and with a whole level square round it, a
citadel. Woods, scrub and stones are no field until you shape the ground or clear it with the Level tool. A full home
sends out a walker to settle somewhere new, if there is room for one. Every person adds to your mana, and shaping the
land spends it; land raised out of the sea costs double. You shape only where your own people are near.

#### The voyage

Play opens a map of the sea and twenty islands, each a world to win; winning one opens the next, and the cart keeps
what has been won. Six families sail from one to the next. They are the first to settle every world, and their homes are
known by name; when a home of theirs is stormed, or burned, or swallowed, somebody may not get out, and from then on a
stone for them goes wherever the others do. They remember who it was, and where. A world lost can be tried again at
once, and costs nothing.

![The voyage: the map of the sea, its islands and the six families](games/groundswell/art/voyage-map.jpg)

| | |
|---|---|
| ![Sallow Fen: peat water and reeds, and a bog opening under the rival's homes](games/groundswell/art/voyage-fen-2.jpg) | ![White Shore: snow on the roofs and the pines, by a cold sea](games/groundswell/art/voyage-snow.jpg) |

| Worlds | |
|---|---|
| Landfall, The Skerries | land, homes and mana, and a god who is slow to wake |
| Long Valley, The Ring | the rally flag, and the four things your people can be told to do |
| Narrow Neck, Broken Cliffs, Deepwood, White Shore | raiders, and land that helps or hinders them |
| Table Rock, Sallow Fen, Hearthmoor, The Kettle, Low Country, Far Lights | the six powers, one at a time, each on land that is hard to win without it |
| Lantern Lakes, Winter Wall, The Dry Steps, Two Roads, The Last Wood, The Old Country | everything there is |

They are played on cliffs, rings, fens, lakes and one long valley, by day, at dusk, by moonlight, in autumn and in snow.
A single match against a rival of your choice is a press away from the map.

#### The six powers

When there is mana enough, a power in the bar lights. Choose it, aim it with the cursor (it shows what it would reach, and
whose homes), and A casts it.

| Power | Mana | | Its answer |
|---|---|---|---|
| Landbreak | 150 | the ground tears open along a line and drops; homes on it fall | level the broken ground, and your people build again |
| Mire | 300 | a bog, which swallows whoever walks in and whatever stands in it | drain it with the Level tool, or shape the ground |
| Champion | 400 | your leader goes out to burn the rival's homes, one after another, alone | cut its road with water, bog it, or meet it all together; it goes home when there are three homes left |
| Firemount | 500 | a mountain heaves up and pours out lava, which runs downhill and burns what it meets | raise ground in its way; clear the rock when it has cooled |
| Great Tide | 600 | the sea rises over all the lowest land in the world, yours too, and leaves wreckage on the fields | live a step up from the shore; clear the fields |
| The Call | 800 | the Groundswell: the hill rises in a minute, and the last battle with it | have more people than the rival by then |

The rival has them too, at the same prices: its hand hovers over the place while it gathers one, the ground there is ringed
in red, and Y takes you to it. People run from what they see coming. A people with three homes or fewer cannot be struck.

#### The rival

Another god has the island across the sea, and plays by the same rules: its hand moves over the map, and the panel at
the top left says what it is at. Pick it as a match begins: gentle, fair or fierce. They differ only in how quick and
how clever the hand is, never in what it is given.

| Rival | |
|---|---|
| gentle | a slow hand that rests often; crosses the sea after eight minutes and seldom fights; breaks the land, and lays bogs; calls the last battle late |
| fair | a person's pace; crosses after six minutes, and fights when it is the stronger; champions and firemounts too; calls the last battle when well ahead |
| fierce | a quick hand that hardly rests; builds for six minutes, then crosses, and gathers its people before it strikes; every power there is; calls the last battle as soon as it is ahead |

Raise a bridge of land to reach it, or wait for its own. Set your people to Fight and they storm its homes; every band at
a home's walls counts, so strike together. A home taken is yours, and some of its people with it. Leave the rival no people and you have won; lose all of yours and it has.

There is no clock. The other way to end it is The Call: when your people are the stronger, cast it, and a minute later
the Groundswell comes. The rival casts it too, when it thinks it would win, and when a match has gone on long with
neither people able to finish the other; a gentle rival waits long, a fierce one calls as soon as it is ahead. A hill
heaves up out of the sea in the middle of the world, every home empties, and both peoples march to one last battle. They draw up in ranks on either side of the hill, and meet. You
can still shape the land under them: whoever stands higher strikes harder, whoever stands in water hardly strikes at
all, and where dry ground is narrow the bigger host cannot bring all its people to bear. Plant the flag and your people
stand there; choose Fight and they go for the rival. The first four powers can still be cast. When one people has ten
times the other's, it is over: the battle has no clock either, and two hosts that will not come to each other are
drawn together.

## rainfield (working name)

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

### Screenshots

<p align="center"><img src="games/rainfield/art/cover.jpg" alt="rainfield: the island over the sea of cloud at dusk" width="300"></p>

| | |
|---|---|
| ![A minute in: the rim walled with stone and the first lake held](games/rainfield/art/shot-1.jpg) | ![A walled lake with a moonlily on it and an ember falling](games/rainfield/art/shot-2.jpg) |
| A minute in: the rim walled with stone and the first lake held | A walled lake with a moonlily, the veil of light behind the island, an ember falling |
| ![The ember lands: the lake boils away in steam](games/rainfield/art/shot-3.jpg) | ![A rain cloud over its four landing cells](games/rainfield/art/shot-4.jpg) |
| The ember lands: the lake boils away in steam | A rain cloud over its four landing cells, inside the walls |

### Controls

Pad first: the d-pad or the left stick moves the piece (up is away from the camera), the left and right face
buttons turn it, the bottom one drops it, the top one calms the field, the shoulders turn the view. The keyboard
plays as pad 0 on every wasmcart host.

Touch and the mouse: tap a cell to put the piece there and drop it, or drag to move it without dropping; the turn, drop
and calm buttons at the bottom right show once a finger or the mouse is used. Any finger works, not only the first.

## Building

```sh
scripts/fetch-deps.sh               # the pinned engine SDKs (scripts/deps.lock)
scripts/build.sh                    # build/native (this machine) and build/cart-wgpu (the dual GL + WebGPU carts)
scripts/build.sh rainfield          # only some apps
```

The carts are `build/cart-wgpu/carts/groundswell.wasc` and `rainfield.wasc`; `groundswell_auto.wasc` and
`rainfield_auto.wasc` play themselves.

## Tests

For both games:

| Command | Does |
|---|---|
| `node tests/cart-smoke.mjs [game ...]` | a short headless run of each cart |
| `node tests/cart-art.mjs [game ...]` | the launcher art each cart carries |
| `node tests/cart-version.mjs [game ...]` | every cart's manifest carries this build's version |
| `node tests/check-no-keys.mjs` | the games bind and name no keys |

Groundswell:

| Command | Does |
|---|---|
| `node tests/groundswell-rules.mjs` | the rules, with no GPU |
| `node tests/groundswell-matches.mjs` | whole matches, the newcomer bot against each rival |
| `node tests/groundswell-campaign.mjs` | every world of the voyage, played by a bot |
| `node tests/groundswell-last.mjs` | the last battle alone, at set odds |
| `node tests/groundswell-pad.mjs` | the cart on the pad alone, on romdev, GL and WebGPU |
| `node tests/groundswell-twins.mjs` | GL and WebGPU draw the same picture |
| `node tests/groundswell-grounding.mjs` | nothing floats |
| `node tests/groundswell-sea.mjs`, `groundswell-opening.mjs`, `groundswell-save.mjs`, `groundswell-flash.mjs`, `groundswell-perf.mjs` | the sea has no grid, the opening in a home shows the ground, the save through a power off, no power strobes, the frame cost |

rainfield:

| Command | Does |
|---|---|
| `node tests/rainfield-rules.mjs` | the rules with no GPU: a newcomer bot finishes level 1, the start is forgiving, every tremor is telegraphed, and the newcomer and a competent bot play levels 1 to 10 on 200 seeds each with no spike in the losses (the table goes to `out/balance.md`); each with a control that must fail |
| `node tests/gate.mjs --gates-file rainfield-gates.json` | the self-playing cart, native and on romdev, GL and WebGPU |
| `node tests/rainfield-newcomer.mjs` | the newcomer bot finishes level 1 through the pad, on romdev |
| `node tests/rainfield-pad.mjs` | the cart on the pad alone, on romdev |
| `node tests/rainfield-pointer.mjs` | a game played by pointer alone on romdev, GL and WebGPU: a tap, a drag and the three buttons, each through another pointer slot (the mouse and four fingers); the control (`RAINFIELD_TOUCH=off`) must fail every step |

CI builds both carts, runs the checks that need no GPU of its own (prompts, keys, art, version, a smoke run on
software WebGPU, each game's rules), and on a `v*` tag publishes both carts as a GitHub release.

## Credits and licences

- **Groundswell**: its code is under the MIT licence, in [games/groundswell/LICENSE](games/groundswell/LICENSE). The
  stone, tile, timber, ground and leaf photographs are CC0, from [Poly Haven](https://polyhaven.com);
  [games/groundswell/assets-src/CREDITS.md](games/groundswell/assets-src/CREDITS.md) lists each. The buildings,
  people and trees are the game's own.
- **rainfield**: no licence has been chosen for it yet. Sound and music are synthesised by the game at load.
- Both games use the font Cinzel (SIL Open Font Licence; `games/<game>/assets/fonts/`).

Each game's changes before it moved here are in `games/<game>/CHANGELOG.md`.
