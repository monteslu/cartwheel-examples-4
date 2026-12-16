# rainfield: changes before cartwheel-examples-4

The game's own versions, from its first release to 0.3.1, when it lived in a repository of its own. Later changes
are in the [repository's changelog](../../CHANGELOG.md).

## 0.3.1

- **Show controls**: a new row in Settings, On by default, hides the list of controls on the left of the screen. The
  touch buttons and the calm prompt stay.
- The stone weight's warning no longer runs into its label: while the peaks glow it reads "PEAKS, falls in 6".
- cartwheel-engine v0.127.0 (from v0.126.5).

## 0.3.0

- **A larger island**: the camera stands closer and the island is in the middle of the screen. The next piece is at the
  lower left, the level has a small box of its own at the upper right, and the spill, the stone weight and the calms are
  at the lower right.
- No text over the island: the controls are a column on the left, and the hint is beside the next piece, on two lines
  when it is long.

## 0.2.1

- cartwheel-engine v0.126.5 (from v0.126.3; three.c v0.187.69): a game with more than 512 debug fields no longer
  writes over the engine's memory, and native WebGPU no longer crashes now and then drawing with triangle culling on.
- The program tables are surveyed again with the new survey, which also walks Auto's in-between quality rungs (High
  with shadows Medium, Medium with ambient occlusion off, Low with effects Very Low), so no mesh draws without its
  shadows or fog when Auto steps onto one of them.

## 0.2.0

- **Touch and the mouse**: tap a cell to put the piece there and drop it, drag to move it without dropping, and turn,
  drop and calm buttons the game draws (the host draws no pad for rainfield). Every pointer slot works: the mouse and
  any finger. A new romdev gate plays a game by pointer alone through five slots, on GL and WebGPU.
- **The water is one smooth sheet**: its tint follows a depth smoothed across the cells, the ripples are the same in
  every direction and never streak, and the dusk sky is mirrored in it softly by fresnel. The foam line along the shore
  stays.
- **Balance through level 10**: rain clouds and breakers keep to the clock (a few seconds apart, closer each level), so
  quicker hands earn more stone, not more water; rain rises in even steps; embers thin out level by level; a hole the
  water drains through gets its own hint; a calm deals stones for a new rim and holds the rain off; a settling takes
  the rim only when it stands two above the inside. The rules check now plays a newcomer and a competent bot through
  levels 1 to 10 on 200 seeds each and fails on any spike (with a control that must fail).
- cartwheel-engine v0.126.3 (from v0.120.0).

## 0.1.0

The first release: one dual GL + WebGPU cart, `rainfield.wasc`.

- The rules: stone, carve, rain clouds, embers, breakers, frost and calm on a floating plot; lakes, the spill, the stone
  weight and its telegraphed settling; moonlilies and the veil of light as multipliers; ten levels.
- Pad-first controls with on-screen prompts, a hint line, every piece's landing cells shown on the island.
- The dusk look: a sea of drifting cloud lit by a low sun, moss and strata on the island with a crag hanging under it,
  sun shadows, ambient occlusion, water tinted by depth with the dusk mirrored in it and a foam line along the shore,
  caustics on the lake beds, steam rising from boiled lakes, carved stone and crystal pieces.
- Sound and music synthesised at load; launcher art from the cart.
