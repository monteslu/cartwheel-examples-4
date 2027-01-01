# Foreshore

![Meeting an oncoming hatchback at sunset](art/hatch.jpg)

[Watch the first 22 seconds of the earlier v0.48.0 race](https://github.com/monteslu/cartwheel-examples-4/releases/download/v0.48.0/foreshore-preview-gull-point.mp4) · [Download the cart](https://github.com/monteslu/cartwheel-examples-4/releases/latest/download/foreshore.wasc)

One last run to the harbour. Stay in the blue rider’s wake, watch for oncoming headlights and carry your speed through the last bend. The first board across the stripe wins.

## Learn to ride

[Watch all three lessons, a missed pass and the start of Open, 32 seconds at 1080p60](https://github.com/monteslu/cartwheel-examples-4/releases/download/v0.49.0/foreshore-preview-learn-to-ride.mp4)

Press **West** on the title screen to practise three short sections of the race. Follow the blue rider, steer past an oncoming car and time your slide through a bend. Each section waits for your first move and plays in slow motion. A missed cue brings you back to the start of that section with a tip for the next try.

Finish all three and press **South** to race Open at full speed. Practice leaves your records untouched.

![The release cue in the last section of practice](art/lesson.jpg)

## Choose your run

Use left or right on the title screen to pick a class. The demonstration changes with your selection. Each class keeps its own best time and best score.

| Class | What to expect |
|---|---|
| Open | Race 1.12 km along the cliff road with some steering help. |
| Pro | Take on a quicker rival with full control of your line through the bends. |
| Slalom | Chase a medal through 16 timing gates on a closed road. |
| Cruise | Explore without cars or a rival. The shoulders slow you down and let you ride back onto the road. |

| Gamepad | Action |
|---|---|
| Left stick or directional pad | Carve, or select a class on the title screen |
| South face button | Start, retry or hold to tuck |
| West face button | Learn to ride from the title or hold to slide in a bend |
| North face button | Switch between Chase, Trucks and High |
| East face button | Return to the title |
| Start | Pause |

Use small stick movements for corrections and the directional pad for full steering. On controllers with rumble, feel for two kicks at launch, a short tap as you cross a raised centre marker and a pulse when you can release a slide. Tap **North** again during a camera move to head straight for the next view.

![Planting a hand beside the board on the way into a bend](art/slide.jpg)

## Race the clock

[Watch the first 24 seconds of Slalom at 1080p60 with sound](https://github.com/monteslu/cartwheel-examples-4/releases/download/v0.50.0/foreshore-preview-slalom.mp4)

From Open, tap left or right twice to select **Slalom**. Follow the arrows into the gaps between the timing poles. The white mark below the next gate distance shows your board position. Get it inside the orange band and the band turns cyan.

A clear gate earns 100 points. Thread the middle for 225. A miss adds 2.50 seconds and breaks your scoring streak. Keep riding through the next bend. Once you have a personal best, the timer compares each clean split against that run.

| Medal | Time including penalties |
|---|---|
| Gold | 43 s or faster |
| Silver | 49 s or faster |
| Bronze | 58 s or faster |

![Carving through gate twelve in the low camera](art/slalom.jpg)

## Find the fast line

* **Draft.** Hold a tuck behind the blue rider. The cyan gauge shows the shelter you’re getting from the wind. Keep it up for just under a second to score.
* **Slide.** Steer into the bend and hold Slide. When the cyan release bar appears, let go of Slide while holding Tuck. The wheels bite and you recover part of the speed you lost. Wait too long and the opportunity passes.
* **Pass.** Check the warning at the top of the screen. A close pass is worth 225 points. A collision ends the race. The gravel at the edge costs speed, and crossing the shoulder ends an Open or Pro run.
* **Chain.** Link passes, recoveries, overtakes and clean exits within six seconds of each other to build a multiplier up to five. The orange bar under your score shows how long you have left.

Look for the four pale streaks behind a slide. Each wheel leaves a mark where it crosses the stones. The loose fragments that bounce up at the shoulder are a cue to carve back onto the tarmac.

![Passing the red coupe, with the driver visible behind the wheel](art/pass.jpg)

The cars approach from either lane. As they draw near, a second camera looks uphill from the windscreen to capture the road, riders and trees reflected in the glass and paint. The front wheels steer through each bend and all four follow the bank independently.

![The lighthouse and moorings on the final approach](art/harbour.jpg)

## Build and verify

Run from the repository root with the pinned SDKs installed. The rendering checks use romdev.

```sh
scripts/build.sh foreshore
tests/foreshore-rules.sh
node tests/foreshore-coach.mjs
node tests/foreshore-play.mjs
node tests/foreshore-slalom.mjs
scripts/foreshore-make-art.sh
scripts/build.sh foreshore
node tests/cart-art.mjs foreshore
node tests/cart-version.mjs foreshore
```

The simulation test rides all four classes and checks victory, defeat, traffic, shoulder limits, restart, the slide timing window and the unattended title run. To regenerate the steering trace after a physics change, use `tests/foreshore-rules.sh replay > tests/foreshore.inputs`.

The lesson test checks analogue steering, interrupted camera moves, rumble, retries and the transition into Open. Run `node tests/foreshore-coach.mjs webgpu --film` to record a first lesson and the opening of a race in `out/gate/foreshore/learn-to-ride-webgpu.mp4`.

The Slalom test runs a gold time of 41.38 seconds, misses a gate on a retry and checks the stored splits on another attempt. Regenerate its input trace with `tests/foreshore-rules.sh slalom > tests/foreshore-slalom.inputs`. To record the full gold run in `out/gate/foreshore/slalom-webgpu.mp4`, use `node tests/foreshore-slalom.mjs webgpu --film`.

The race test checks the Open finish, 4 clean exits, 4 close passes and 4,850 points on GL and WebGPU. Each input lasts six ticks. Changing the screenshot list leaves the inputs on the same simulation frames.

```sh
node tests/foreshore-play.mjs webgpu --stretch
node tests/foreshore-play.mjs webgpu --traffic --stretch
node tests/foreshore-play.mjs webgpu --film
```

The first command adds extra camera checks. The second checks all seven encounters, including three wide passes that must not score. The last records one continuous run from title to finish in `out/gate/foreshore/gull-point-webgpu.mp4`. All three use the same inputs as the full replay.

## Assets

The starting mesh is the [CC0 cyclist by tevy](https://tevy.dev/models/cyclist). The [rider tools](../../scripts/skybreak-rider/README.md) describe how to unpack it. To build the eleven riding poses and equipment, run [foreshore-pose.py](../../scripts/foreshore-pose.py) with NumPy and embreex installed.

```sh
python3 scripts/foreshore-pose.py /path/to/cyclist.json games/foreshore/assets/skate.bin
```

The scene shares Skybreak’s pines, meadow, gneiss and [Lato Black Italic](assets/fonts/LICENSE). The sunset panorama was generated with OpenAI image generation. [foreshore-road.py](../../scripts/foreshore-road.py) builds the aggregate texture and rolling sound with NumPy and Pillow. Run it in the assets directory. The game synthesizes wind, wheel slip, surf, engines, impacts and pass sounds at startup.

![Crossing the line at Gull Point](art/finish.jpg)
