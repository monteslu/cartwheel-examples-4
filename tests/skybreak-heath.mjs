// Hold the pedals through the high pasture beyond the first fork. The
// player and guide leave the ground at different times on five rises.
import assert from 'node:assert/strict';
import { mkdirSync } from 'node:fs';
import { call, openCart, ROOT } from './lib/romdev.mjs';
import { checkWorld } from './lib/skybreak-frame.mjs';
const gpu = process.argv[2] || 'webgpu';
const want = key => process.argv.includes('--' + key);
const video = want('video');
const root = ROOT + '/out/skybreak-heath/';
mkdirSync(root, { recursive: true });
const tour = want('switch');
const view = tour ? 0 : want('chase') ? 2 : want('shoulder') ? 1 : 0;
const name = tour ? 'tour' : ['helmet', 'shoulder', 'chase'][view];
const key = root + name + (want('look') ? '-look' : '') + '-';
const cart = await openCart('skybreak', { gpu, seed: 42, tag: 'skybreak-heath' });
const pedal = { south: true };
async function play(n, pad = {}) {
  await call('input', { op: 'set', ports: [pad] }, cart.session);
  await cart.step(n);
}
async function tap(k) {
  await play(3, { [k]: true });
  await play(3);
}
async function state() {
  return Object.fromEntries(
    Object.entries(await cart.state())
      .filter(([k]) => k.startsWith('game.'))
      .map(([k, x]) => [k.slice(5), x]),
  );
}
async function sample(t, camera) {
  const f = key + t + '-' + gpu + '.png';
  const s = await state();
  await cart.shot(f);
  checkWorld(f);
  assert.equal(s.camera, camera);
  assert.equal(s.phase, 1);
  assert.equal(s.trail, 1);
  assert.equal(s.tick, t);
  console.log(
    t,
    s.applause,
    s.camera,
    s.distance.toFixed(2),
    s.velocity.toFixed(1),
    s.guideHeight.toFixed(2),
    s.lookX.toFixed(2),
    s.lookY.toFixed(2),
  );
  return s;
}
try {
  await play(15);
  for (const k of ['south', 'left', 'up', 'up', 'l']) await tap(k);
  for (let k = 0; k < view; k++) await tap('r');
  const start = 1272,
    end = start + 1560;
  const shots = [
    1302,
    1326,
    1350,
    1380,
    1404,
    1440,
    1482,
    1530,
    1572,
    1600,
    1616,
    1628,
    1644,
    1654,
    1667,
    1680,
    1704,
    1734,
    1761,
    1796,
    1832,
    1850,
    1865,
    1886,
    1915,
    1944,
    1972,
    2020,
    2073,
    2097,
    2114,
    2138,
    2162,
    2189,
    2238,
    2296,
    2344,
    2380,
    2418,
    2430,
    2446,
    2460,
    2477,
    2490,
    2510,
    2544,
    2578,
    2610,
    2648,
    2693,
    2724,
    2748,
    2760,
    2783,
    2800,
    end,
  ];
  const points = new Set([1350, 1616, 2114, 2460, 2760]);
  let heard = false;
  let camera = view,
    at = start;
  const steps = [];
  await play(start + 1, pedal);
  if (!video) await sample(start, camera);
  for (const t of shots) {
    const pad = { ...pedal };
    if (tour && [1644, 2138, 2477].includes(t)) {
      pad.r = true;
      camera = (camera + 1) % 3;
    }
    if (want('look')) {
      const gaze =
        t > 1530 && t <= 1654
          ? [0.12, -0.23]
          : t > 1734 && t <= 1886
            ? [0.42, -0.1]
            : t > 1886 && t <= 1944
              ? [0.29, 0]
              : t > 2073 && t <= 2138
                ? [0.09, -0.27]
                : t > 2344 && t <= 2460
                  ? [-0.21, -0.19]
                  : t > 2477 && t <= 2544
                    ? [-0.48, 0.27]
                    : t > 2693 && t <= 2760
                      ? [-0.21, -0.27]
                      : null;
      if (gaze) pad.axes = { rx: gaze[0], ry: gaze[1] };
    }
    if (video) steps.push({ frames: t - at, input: { ports: [pad] } });
    else {
      await play(t - at, pad);
      const s = await sample(t, camera);
      if (s.applause > 0) heard = true;
      if (points.has(t)) assert.ok(s.guideHeight > 0.1);
      if (t === 2460) assert.ok(s.guideHeight > 3);
    }
    at = t;
  }
  if (!video) assert.ok(heard, 'No trackside response on the jumps');
  if (video)
    await call('frame', { op: 'video', frames: end - start, steps, path: key + gpu + '.mp4' }, cart.session);
  const s = await state();
  assert.equal(s.camera, view);
  assert.equal(s.tick, end);
  assert.equal(s.phase, 1);
  assert.ok(s.distance > 305 && s.distance < 312);
} finally {
  await cart.close();
}
