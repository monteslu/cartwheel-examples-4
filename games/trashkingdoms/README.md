# Trash Kingdoms

![The dumpster knights](art/title.jpg)

Ruffles found a crown in the recycling. By morning, Baron von Bin had sent
him a bill for six years of unpaid crown tax. The kingdom has decided to appeal.

[Download the single-player cart](https://github.com/monteslu/cartwheel-examples-4/releases/latest/download/trashkingdoms.wasc)

## Meet the knights

Press the left face button on the title screen to open the illustrated roster.
Browse with left and right, then use the right face button to return. Each knight
shows off a prized possession and explains their role in a fight.

![Sir Honks and the Royal Flush](art/honks.jpg)

Ruffles pulled Excalifork from a frozen lasagna. Fizz bottles Eau de Dumpster.
Pip delivers the Acorn Express. Mabel packs bandages in a sardine tin. Buck
swings the Gravy Train. Sir Honks insists his plunger is a lance.

![The plunger flies at the north bridge](art/plunger.jpg)

## Meet the raiders

Open **Meet the knights**, then press the top face button to switch sides in the
guide. Browse the six raiders for a clue about which fighter each one targets.
Press the same button again to return to your crew.

![Brutus the French bulldog and his trusty rubber chicken](art/brutus.jpg)

Whiskers baits the Cheddar Shredder. Fuse delivers explosive Airmail.
Clawdia throws a fishbone comb. Brutus insists you throw Sir Squeaks back.
Grub is still figuring out who the bug spray is for.

![Brutus leads the Foundry guard](art/bulldog.jpg)

The wild boar guarding the Foundry is Baron von Bin, Lord of the Landfill.
His crown is a gold trash can. His weapon is the Final Notice.

Time a guard to return a raider's weapon. Against Baron von Bin, watch who gets
stamped. The red fine is for show. Your supplies are safe.

![Baron von Bin and the Final Notice](art/baron.jpg)

![A counter stamps Baron von Bin instead](art/denied.jpg)

## Command the canal

![Three simultaneous orders](art/orders.jpg)

All three squads are on the field from the start. The Crown Guard marches with Ruffles
and Fizz. Sir Honks and Pip lead the fast Swiftwings. Buck and Mabel form the Ironbacks,
a slower pair that can take a beating. Each squad keeps moving when you switch away.

| Gamepad | Map action |
|---|---|
| D-pad or left stick | Aim anywhere on the field. The line previews the route, including the bridge your squad will use. |
| Bottom face | Send the selected squad to the cursor. Issue another order to redirect it. |
| Right face | Cycle to the next surviving squad and follow it. |
| Right and left shoulders | Hold to zoom in or out between the full field and 3.65×. The inset tracks the other squads. |
| Top face | Freeze the tactical clock to issue orders. Press again to resume. |
| Left face | Spend two supplies to recover up to 35 strength and march faster for six seconds. |

![Tracking Sir Honks and Pip](art/bridge.jpg)

Try sending the Crown Guard north to Burger Keep, the Ironbacks south to the
Glasshouse and the Swiftwings across the north bridge to the Big Wheel.
The yellow diamond follows your selection. Mint marks your side, red marks raiders.

## Open the Foundry

Stay at a post for two uncontested seconds to capture it. Each produces one supply
every eight seconds, up to a shared stock of twelve. A post grants its bonus while
you hold it. Your keep and friendly posts heal stationary and passing squads.

| Outpost | Crew bonus |
|---|---|
| Burger Keep | 25 extra health |
| Glasshouse | Three armor |
| Big Wheel | Faster attacks |
| Tire Gardens | Four attack |

Hold any three posts continuously for 15 seconds and send a squad to the Foundry
on the east bank to face Baron von Bin. The garrison tries to retake your eastern
posts. If you drop below three, the siege timer resets. If raiders occupy your
keep for six seconds, or all three squads fall, the night is lost.

![Three posts held](art/siege.jpg)

## When armies meet

The camera closes in on contact. The tactical clock stops while the fight plays out.
A nearby allied squad lends its leader as a third fighter. With that support and
two supplies, use **Pincer attack** during the countdown to rout a raiding party
on the field. Fighting it out instead earns a choice of army upgrades on victory.
Baron von Bin always fights.

![The Baron steps out to defend the Foundry](art/gate.jpg)

| Fighter | What they do |
|---|---|
| Ruffles | Deals double damage when the target is down to a third of its health |
| Fizz | Poisons the entire opposing crew |
| Pip | Shoots the enemy with the lowest fraction of health |
| Mabel | Heals the most wounded ally or attacks if everyone is healthy |
| Sir Honks | Delays a winding attack when he catches the attacker early |
| Buck | Soaks up nine extra points of direct damage |

## Fight

![The north bridge skirmish](art/fight.jpg)

Your crew attacks on its own. Use the three orders shown along the bottom.

* **Guard** when the marker enters the green strip. You have 18 ticks, about a third
  of a second. A counter protects the entire squad and hurts the attacker. Consecutive
  counters hit harder. An early guard can leave you recovering when the hit lands.
* **Rotate** to move the lead to the back and bring the next living fighter forward.
  This takes two seconds to recharge. Watch the diamond above the target. Fuse dives
  at the weakest ally even if you move them.
* **Royal Rush** spends a full meter to hit every enemy and heal every surviving ally.
  Attacks and counters fill the meter. Save a rush for the Baron's faster second phase.

Squads carry their remaining strength back onto the map. A defeated pair is out for the night.

A loss lets you retry the same night. A win saves the next night and changes the enemy
lineups. Their strength climbs through night nine. Move left or right on the title screen
to replay unlocked nights. Your best unlock stays saved.

![Baron von Bin](art/boss.jpg)

## Build and check

From the repository root, run `scripts/fetch-deps.sh` and `scripts/build.sh trashkingdoms`.
The dual WebGPU and GL cart is `build/cart-wgpu/carts/trashkingdoms.wasc`.
Run `tests/trashkingdoms-rules.sh` for simulation checks. The romdev playthrough
`node tests/trashkingdoms-play.mjs` drives the cart from the title to the next night on both backends.
Use `scripts/trashkingdoms-make-art.sh` to refresh launcher art from the WebGPU run.
Run `node tests/trashkingdoms-play.mjs --video` to record the march and zoom clip with game audio.

## Credits

Original AI-assisted character, item and environment illustrations made with OpenAI image
generation. The cart synthesizes its music and sound effects. Cinzel ships under the
[SIL Open Font License](assets/fonts/Cinzel-OFL.txt).
