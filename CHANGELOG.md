# Changelog

## 0.1.0

The first release of cartwheel-examples-4: two games that each had a repository of their own, now side by side, with
the history of both.

- **Groundswell**, as it was at its 0.8.3, and **rainfield**, as it was at its 0.3.1. Neither game's rules, looks or
  controls have changed. Their earlier changes are in `games/groundswell/CHANGELOG.md` and
  `games/rainfield/CHANGELOG.md`.
- Both are on cartwheel-engine v0.129.3 (Groundswell from v0.127.4, rainfield from v0.127.0). What that brings to a
  player: the Graphics page of each game has a new first row, Display resolution (Auto, 720p, 1080p, 1440p, 2160p),
  where the host can change size.
- One build for both (`scripts/build.sh`), one CI run that builds and checks both carts, and one release that ships
  `groundswell.wasc` and `rainfield.wasc`, each a dual GL + WebGPU cart.
- A game's own scripts carry its name (`scripts/groundswell-make-art.sh`, `scripts/rainfield-survey.sh` and so on),
  Groundswell's asset sources are in `games/groundswell/assets-src`, and its licence in `games/groundswell/LICENSE`.
