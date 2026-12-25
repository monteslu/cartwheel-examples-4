# Working in cartwheel-examples-4

Six games built with [cartwheel-engine](https://github.com/monteslu/cartwheel-engine), one directory each under
`games/`: `groundswell`, `rainfield`, `crownfall`, `trashkingdoms`, `skybreak` and `foreshore`. They build against the prebuilt engine SDKs pinned in `scripts/deps.lock`
and ship as one dual GL + WebGPU cart each (`build/cart-wgpu/carts/<game>.wasc`). There is no GL-only cart: test GL
by running the same cart on a GL host.

## Build and test

| Command | Does |
|---|---|
| `scripts/fetch-deps.sh` | fetches the pinned SDKs and the engine source at the same commit (its test tools) into `deps/` |
| `scripts/build.sh [app ...]` | builds `build/native` (this machine) and `build/cart-wgpu` (the carts that ship); `TARGETS=native` for one tree |
| `node tests/gate.mjs --gates-file <game>-gates.json [gate ...]` | runs a game's gates (`tests/<game>-gates.json`; rainfield has one): the same run on every host it names, frames and debug state compared, each with a control run that must fail |
| `node tests/cart-smoke.mjs [game ...]` | a short headless run of each game's cart (run it locally; CI only builds and checks the carts) |
| `node tests/cart-art.mjs [game ...]` | each cart's launcher art, with controls that must fail |
| `node tests/cart-version.mjs [game ...]` | every cart's manifest carries this build's version, with a control that must fail |
| `node deps/cartwheel-engine/tools/check-prompts.mjs games/<game>` | the prompt check (CI runs it for every game in `PROMPT_GAMES`) |
| `node tests/check-no-keys.mjs` | the keys guard: no `key:` binding in any game's input map and no key name in a game's strings (`--control` runs it on `tests/keys-guard-fixture`, which it must catch line for line) |

Layout: a game's own tests are `tests/<game>-*.mjs`, its own scripts `scripts/<game>-*` (`-make-art.sh`, `-survey.sh`;
groundswell also `-burst.mjs` and `-look.sh`). What the games share has no game in its name: `scripts/build.sh`,
`scripts/fetch-deps.sh`, `scripts/look.mjs`, `scripts/rd.mjs`, `tests/gate.mjs`, `tests/cart-*.mjs`,
`tests/check-no-keys.mjs`, `tests/lib/`. A new game goes into `GAMES` and `PROMPT_GAMES` in
`.github/workflows/ci.yml`, and into the lists in `tests/cart-art.mjs` and `tests/cart-smoke.mjs`.

Gates and screenshots that use the GPU go through the engine's GPU lock, which also keeps them off the desktop:
`node deps/cartwheel-engine/tools/with-gpu-suite.mjs <name> <command>`. The carts' gates run on romdev
(127.0.0.1:7331, or `ROMDEV_URL`), in ranges: one frame step or one input timeline a span, never a call a frame.
Split a game's whole suite into short lock holds rather than one long one.

The repository pins one engine release for all six games. When you move the pin, change the engine commit and every
SDK line (with its sha256) in `scripts/deps.lock`, run `scripts/fetch-deps.sh`, build all six games, and run the smoke,
art, version and prompt checks plus the gates of whatever the engine's changelog between the two pins can change.
Say in the CHANGELOG which checks ran.

Releases: `CHANGELOG.md` has one section a released version (`## <version>`, no section for unreleased work); a `v*`
tag on a commit that is green on main publishes all six carts. Fixes are a patch version, features a minor one.

## Rules for all six games

- Prompts through `cartwheel/prompt.h`: text names the action and the engine draws the glyph. No key names, no `key:`
  bindings, never a button's letter or colour in text or art.
- No strobe: every flash swells and fades. No screen shake: the pad rumbles.
- The perf bar is 8.33 ms a frame on the Radeon 890M at 1080p. Lowering the render resolution is not a fix.
- All text in plain words and no em-dashes.

## Groundswell

| Path | What |
|---|---|
| `games/groundswell/src/sim.c` | the rules (no engine calls): the land lattice and its slope rule, the water's flow, walkers, settlements and their fields, mana, the rally flag and the modes |
| `games/groundswell/src/powers.c` | the six powers' rules: what each does, what it costs, its warning, what the land does about it |
| `games/groundswell/src/battle.c` | the last battle's rules: the two hosts and their ranks, how hard a band strikes and from what ground, when it ends |
| `games/groundswell/src/fx.c` | what they look like: clouds and flame (one sorted draw), falling rock, the lava's sheet, the tear in the shown ground, the ground's paint |
| `games/groundswell/src/god.c` | a god that is not the player: the newcomer bot (the hints on the screen and nothing else), the hints, and the rival god, whose levels are the table `GOD`: a hand's speed, its rests, what it looks at, when it crosses the sea, when it fights and when it casts The Call (the last battle comes no other way: there is no clock); never anything the player does not have |
| `games/groundswell/src/worlds.c` | the campaign's twenty worlds: the table (`GW`), each shape of land, who the rival is (a level of god.c, bent: `gs_manner`), and the map's islands; rules only |
| `games/groundswell/src/campaign.c` | the voyage: the six families, what is saved (`gc_save`, which only grows at its end; written by `gc_keep` and committed at once), the map, the panels, the ending, and all the words |
| `games/groundswell/src/look.c` | what a world looks like: light, ground, water, leaves, snow, lamps, as a few numbers into the same programs (`gv_season` in view.c: what grows) |
| `tests/groundswell-campaign.mjs` | every world played by the newcomer bot: each ends in 5 to 18 minutes, can be won, and is lost by doing nothing |
| `tests/groundswell-save.mjs` | the save, through a power off, on romdev (unseeded: a seeded run starts with no save) |
| `tests/groundswell-matches.mjs` | whole matches, the newcomer bot against each rival: win rates and lengths |
| `tests/groundswell-last.mjs` | the last battle alone, at set odds: what doing nothing wins, what acting well does, and what a narrow way is worth |
| `tests/groundswell-twins.mjs` | GL and WebGPU draw the same picture: people close and further off, and a wood |
| `tests/groundswell-sea.mjs` | no grid or repeat in the sea, at every zoom (its picture against itself) |
| `games/groundswell/src/models.c` | the people, beasts, trees, crops and flags, built in code |
| `games/groundswell/assets-src/` | what makes the assets: `homes.py` the homes (Blender, headless), `textures.sh` and `foliage.py` the photographed materials, `sounds.py` the sounds, `smoke.mjs` the smoke's sheet (Node), `CREDITS.md` their sources (CC0 only) |
| `games/groundswell/src/sound.c` | what is heard: the tune's layers, the alarm, the fight |
| `games/groundswell/src/miniature.c` | the miniature blur: a pass of the engine's post chain |
| `games/groundswell/src/soak.c` | `groundswell_soak`: the rules with no window (native), what `tests/groundswell-rules.mjs` runs |
| `games/groundswell/src/view.c` | the 3D view: the land's chunks easing to the lattice, the water, people, homes, trees, the cursor, the settle preview, the walkers' ways |
| `games/groundswell/src/hud.c` | the bottom bar, the counts, the hints, the tooltip, the small map in the corner at the bottom right, which the hint and the bar's words keep to the left of (one texture, a few rows made again a frame) |
| `games/groundswell/src/main.c` | the app: controls, the focus (the land, the bar, the small map), the bot through the pad (`groundswell_auto`), debug fields and commands |
| `games/groundswell/shaders/` | `gsland.mjs` the ground, `gswater.mjs` the water, `gssway.mjs` what the wind moves, `gsghost.mjs` the homes (and the opening in one that hides the cursor), `gscloth.mjs` the people's clothes, `gssmoke.mjs` smoke and flame, `gslava.mjs` lava |
| `games/groundswell/programs/groundswell.txt` | the program table; `scripts/groundswell-survey.sh` refreshes it |

Rules for changes:

- Pad only, and only these: the d-pad and the left stick alike, A, B, X, Y, the shoulders and start. The focus is in one
  of three places, and X goes round them: the land, the bar, the small map. There is no other way to the small map. No
  triggers, no right stick, no chords. Prompts through `cartwheel/prompt.h`; no key names, no `key:` bindings
  (`tests/check-no-keys.mjs`).
- The view looks one way (compose for it) and the shoulders step it close, normal and wide about the cursor; the
  quarter turns are still there behind the `quarter` debug command.
- Indirect control only: no selecting a person, no order to one. What the people do and why must show on screen.
- The look is real, and small: photographed stone, tile, thatch, leaf and turf in late golden sun, as a miniature seen
  through a long lens with a narrow band of focus. A place to want to live in; it darkens only when trouble comes.
  Steps in the land, the cursor and the people must read at a glance, whatever it costs the realism. Faction colour is on
  clothes, flags and trim. Every picture in the README is refreshed with a change of the look (`scripts/groundswell-make-art.sh <set>`, a new set name each time).
  `showcase` (a debug command) sets the town the look is judged on.
- No screen shake (the pad rumbles and the land moves); no strobe (every flash swells and fades).
- The campaign is light on words: one line where one will do, and said of a person. A win or a loss is about who lived.
- A mesh whose geometry is changed for another in play (people and trees, by the view) needs the two to differ in their
  `version`: on GL an instanced mesh is told apart by that alone (`FOLK`, `GROW_GEO` in view.c).
- Debug: `world <n>`, `chart [n worlds won]`, `ending`; `GROUNDSWELL_WORLD=<n>` starts in one.
- Everything stands on the shown ground (`gv_ground`), never on the lattice's own height.
- The rules are deterministic and run at 60 ticks a second; the view interpolates.
- Perf bar 8.33 ms a frame on the Radeon 890M at 1080p. `tests/groundswell-perf.mjs` is the measure (`--passes`: each pass's GPU time on WebGPU; `--parts`:
  a part of the picture off at a time). What it has taught: a draw costs about two microseconds on the GPU whatever
  it draws, so a thing in many small meshes is dear in every pass it is in (a home's parts cast their shadow through one
  merged geometry, `home_shadow` in view.c); on WebGPU what is small and hides little stays off the depth prepass
  (`GV_DEPTH_FIRST`, view.h); a full-screen pass that only changes part of the picture blends onto it in place
  (miniature.c).
- All text in plain words and no em-dashes.

## Crownfall

Keep the fixed-step simulation in `games/crownfall/src/match.c` independent of the engine.
Run `tests/crownfall-rules.sh` to check matches and CPU progression. Input, sound, save data and
overlays live in `main.c`. The court and camera live in `arena.c`. The champions and pickups share
a lit mesh in `champions.c`. Run `node tests/crownfall-art.mjs`, `node tests/crownfall-rainbow.mjs`
and `node tests/crownfall-pad.mjs` through the remote GPU pool. Use `scripts/crownfall-make-art.sh` after that run to refresh launcher captures,
then rebuild and verify the packed images.

## rainfield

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
| `games/rainfield/programs/rainfield.txt` | the program table; `scripts/rainfield-survey.sh` refreshes it (native runs off the desktop, then the carts through romdev) |

Rules for changes: pad first, touch too (the touch buttons are drawn by the game, since the manifest declares no pad for the host to draw; `tests/rainfield-pointer.mjs` plays by pointer alone); prompts through `cartwheel/prompt.h`, no key names, no `key:` bindings; no strobe (flashes
swell and fade); no screen shake (the pad rumbles); every gate through romdev on GL and WebGPU; perf bar 8.33 ms a frame
on the Radeon 890M at 1080p.

## Trash Kingdoms

Keep the 60 Hz campaign in `games/trashkingdoms/src/campaign.c` independent of the renderer.
Run `tests/trashkingdoms-rules.sh` for bridge routing, capture, support, night progression, rotation, loss and restart.
Run `node tests/trashkingdoms-play.mjs` through the remote GPU pool for GL and WebGPU.
Use `scripts/trashkingdoms-make-art.sh` to package those captures, then rebuild the cart.
