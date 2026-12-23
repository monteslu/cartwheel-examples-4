# Trash Kingdoms

![The dumpster knights](art/title.jpg)

Ruffles found a crown in the recycling. Now he has until garbage day to turn a
diner, an overgrown amusement park and a pile of wet cardboard into a kingdom.

[Download the single-player cart](https://github.com/monteslu/cartwheel-examples-4/releases/latest/download/trashkingdoms.wasc)

## Win a night

![Choose a district](art/map.jpg)

Four forks give you 16 ways to reach the Collector. Each district gives the whole crew
a guaranteed upgrade and a second prize of your choice. Everyone starts each fight at
full health. Upgrades stack until you win or lose the night.

Move up or down to pick a district. In formation, move left or right between slots and
up or down to cycle through your unlocked fighters. Choosing someone already in the
formation swaps the pair. The lead draws most attacks. The rear adds four attack.

![The starting lineup](art/crew.jpg)

| Fighter | What they do |
|---|---|
| Ruffles | Deals double damage when the target is down to a third of its health |
| Fizz | Poisons the entire opposing crew |
| Pip | Shoots the enemy with the lowest fraction of health |
| Mabel | Heals the most wounded ally or attacks if everyone is healthy |
| Sir Honks | Delays a winding attack when he catches the attacker early |
| Buck | Soaks up nine extra points of direct damage |

## Fight

![The counter window](art/guard.jpg)

Your crew attacks on its own. Use the three orders shown along the bottom.

* **Guard** when the marker enters the green strip. You have 18 ticks, about a third
  of a second. A counter protects the entire squad and hurts the attacker. Consecutive
  counters hit harder. An early guard can leave you recovering when the hit lands.
* **Rotate** to move the lead to the back and bring the next living fighter forward.
  This takes two seconds to recharge. Watch the diamond above the target. Fuse dives
  at the weakest ally even if you move them.
* **Royal Rush** spends a full meter to hit every enemy and heal every surviving ally.
  Attacks and counters fill the meter. Save a rush for the Collector's faster second phase.

![Recruit or upgrade](art/loot.jpg)

A loss lets you retry the same night. A win saves the next night and changes the enemy
lineups. Their strength climbs through night nine. Move left or right on the title screen
to replay unlocked nights. Your best unlock stays saved.

![The Collector](art/boss.jpg)

## Build and check

From the repository root, run `scripts/fetch-deps.sh` and `scripts/build.sh trashkingdoms`.
The dual WebGPU and GL cart is `build/cart-wgpu/carts/trashkingdoms.wasc`.
Run `tests/trashkingdoms-rules.sh` for simulation checks. The romdev playthrough
`node tests/trashkingdoms-play.mjs` drives the cart from the title to the next night on both backends.
Use `scripts/trashkingdoms-make-art.sh` to refresh launcher art from the WebGPU run.

## Credits

Original AI-assisted character, item and environment illustrations made with OpenAI image
generation. The cart synthesizes its music and sound effects. Cinzel ships under the
[SIL Open Font License](assets/fonts/Cinzel-OFL.txt).
