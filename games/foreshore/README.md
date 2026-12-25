# Foreshore

![The coastal descent](art/cliff.jpg)

Race the blue longboarder down a 1.12 km cliff road at sunset. Your opponent starts nine
metres ahead. Catch them by staying low on the straights and carrying speed through the bends.
Cross the finish stripe first to save your best time. Going off the road or hitting a car ends the run.

| Gamepad | Action |
|---|---|
| Left stick or directional pad | Carve left or right |
| South face button | Start, retry or hold for an aerodynamic tuck |
| West face button | Slide to slow down and tighten a turn |
| East face button | Return to the title |
| Start | Pause |

A slide warning appears when the approaching bend demands a hard turn at your current speed.
Try tapping slide as you lean into the bend, then tuck on the way out.
The orange marker tracks your board and the blue marker tracks the rival.
Cars can approach on either side of the centre line. The results count close passes.

![A slide](art/slide.jpg)

## Build and test

Run these commands from the repository root with the pinned SDKs installed.

```sh
scripts/build.sh foreshore
tests/foreshore-rules.sh
node tests/foreshore-play.mjs
scripts/foreshore-make-art.sh
scripts/build.sh foreshore
node tests/cart-art.mjs foreshore
```

The standalone simulation test covers traffic, a shoulder crash, restart, defeat and victory.
Use `tests/foreshore-rules.sh replay > tests/foreshore.inputs` after changing the physics.
The romdev test replays the race on GL and WebGPU. Use `webgpu --gallery` to capture the early turns only.

## Assets

The skaters use the [CC0 cyclist by tevy](https://tevy.dev/models/cyclist).
Run [foreshore-pose.py](../../scripts/foreshore-pose.py) with the unpacked cyclist data
from the [rider tools](../../scripts/skybreak-rider/README.md) to rebuild the four poses.
The scene uses Skybreak's pines, meadow and [Lato Black Italic](assets/fonts/LICENSE).
The sunset panorama was generated with OpenAI image generation.
Run [foreshore-road.py](../../scripts/foreshore-road.py) in the assets folder with NumPy and
Pillow to regenerate the asphalt and the wheel sound.
