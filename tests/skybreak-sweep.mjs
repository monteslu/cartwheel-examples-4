// Win five moves over two crests, then pass the red bike for six.
// Check all six counters, reload the same save and ride the new frame.
import assert from 'node:assert/strict';
import { mkdirSync, copyFileSync, mkdtempSync, rmSync } from 'node:fs';
import { join } from 'node:path';
import { tmpdir } from 'node:os';
import { call, openCart, cartPath, ROOT } from './lib/romdev.mjs';
import { checkWorld } from './lib/skybreak-frame.mjs';
import { skyline } from './lib/skybreak-skyline.mjs';

const gpu = process.argv[2] || 'webgpu',
  flag = k => process.argv.includes('--' + k);
const video = flag('video'),
  tour = flag('switch'),
  reward = flag('paint'),
  upgrade = flag('upgrade');
const camera = tour ? 0 : flag('chase') ? 2 : flag('shoulder') ? 1 : 0;
const root = ROOT + '/out/skybreak-sweep/';
mkdirSync(root, { recursive: true });
let key =
  root +
  (flag('clean') ? 'clean-' : 'hud-') +
  (tour ? 'tour' : ['helmet', 'shoulder', 'chase'][camera]) +
  '-';
const source = cartPath('skybreak'),
  cache = mkdtempSync(join(tmpdir(), 'skybreak-sweep-'));
const file = join(cache, 'skybreak.wasc');
process.env.GROUNDSWELL_CART_DIR = cache;
const pedal = { south: true },
  tuck = { ...pedal, down: true };
let cart;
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
      .map(([k, v]) => [k.slice(5), v]),
  );
}
async function shot(t) {
  const f = key + t + '-' + gpu + '.png';
  await cart.shot(f);
  if (t !== 'guide') checkWorld(f);
  const s = await state();
  console.log(
    t,
    ...[
      'tick',
      'phase',
      'sweep',
      'sweepPeak',
      'sweepMoves',
      'sweepWin',
      'bestSweep',
      'paint',
      'duelTime',
      'duelGap',
      'duelWins',
      'distance',
    ].map(k => Math.round(s[k] * 100) / 100),
  );
  return s;
}
async function session(fn) {
  cart = await openCart('skybreak', { gpu, seed: null, tag: 'skybreak-sweep' });
  try {
    await play(15);
    for (const k of ['south', 'left', 'up', 'up']) await tap(k);
    await fn();
  } finally {
    await cart.close();
  }
}
async function streak(again = false) {
  const start = 264,
    end = again ? 1344 : 2064,
    steps = [];
  let at = start;
  const filming = video && reward === again;
  const skip = reward && !again;
  const menu = await state();
  assert.equal(menu.mode, 5);
  assert.equal(menu.route, 6);
  assert.equal(menu.paint, again ? 6 : 0);
  if (!again && upgrade) assert.equal(menu.bestBalance, 471);
  let view = menu.camera;
  for (let j = 0; j < (camera + 3 - view) % 3; j++) await tap('r');
  if (!!menu.hidden !== flag('clean')) await tap('l');
  if (!filming && !skip) await shot('menu');
  await play(start + 1, pedal);
  view = camera;
  async function ride(t, pad = pedal, inspect = true) {
    const frames = t - at;
    assert.ok(frames > 0);
    at = t;
    if (tour && [446, 702, 1005, 1460, 1735, 2016].includes(t)) {
      pad = { ...pad, r: true };
      view = (view + 1) % 3;
    }
    if (filming) {
      steps.push({ frames, input: { ports: [pad] } });
      return;
    }
    await play(frames, pad);
    if (
      !inspect ||
      skip ||
      (!again && t < 1344 && ![443, 531, 560, 593, 724, 866, 894, 911, 969, 1107, 1246, 1316].includes(t))
    )
      return;
    const s = await shot(t);
    assert.equal(s.phase, 1);
    assert.equal(s.tick, t);
    assert.equal(s.camera, view);
    assert.equal(s.paint, again ? 6 : 0);
    const expect = t < 560 ? 0 : t < 721 ? 2 : t < 889 ? 3 : t < 907 ? 4 : t < 1986 ? 5 : 6;
    assert.equal(s.sweep, expect);
    assert.equal(s.sweepMoves, [0, 0, 3, 7, 23, 31, 63][expect]);
    assert.equal(s.bestSweep, again ? 6 : expect);
    return s;
  }
  await skyline(ride, camera, tour);
  if (!again) {
    await ride(1350);
    await ride(1354, { ...pedal, up: true });
    for (const t of [1398, 1460, 1518, 1561, 1617, 1667, 1706, 1735, 1766, 1798, 1828, 1850])
      await ride(t, tuck);
    await ride(1873, { ...tuck, left: true });
    for (const t of [1888, 1914, 1948, 1978, 1986, 2005, 2016, end]) await ride(t, tuck);
  }
  if (filming)
    await call('frame', { op: 'video', frames: end - start, steps, path: key + gpu + '.mp4' }, cart.session);
  const s = await state();
  assert.equal(s.tick, end);
  assert.equal(s.phase, 1);
  assert.equal(s.camera, camera);
  assert.equal(s.bestSweep, 6);
  assert.equal(s.sweep, again ? 5 : 6);
  assert.equal(s.paint, again ? 6 : 0);
  assert.equal(s.bestBalance, 485);
  if (!again) {
    assert.equal(s.duelWins, 1);
    assert.equal(s.sweepMoves, 63);
    assert.equal(s.sweepWin, 102);
    if (!filming && flag('recovery')) {
      // Run off the cliff, then scrub back across the winning pass.
      // The live combo belongs to the replay frame. The record survives.
      await play(57, { ...pedal, left: true });
      const fall = await shot('fall');
      assert.equal(fall.phase, 4);
      assert.equal(fall.sweep, 0);
      assert.equal(fall.sweepPeak, 6);
      await play(51, { north: true });
      const review = await shot('review');
      assert.equal(review.reviewing, 1);
      assert.ok(review.tick < 1986 && review.tick > 1900);
      assert.equal(review.sweepMoves, 31);
      assert.equal(review.sweepPeak, 5);
      assert.equal(review.bestSweep, 6);
      assert.equal(review.practice, 1);
      await play(65, tuck);
      const resumed = await shot('resumed');
      assert.equal(resumed.reviewing, 0);
      assert.equal(resumed.phase, 1);
      assert.equal(resumed.sweepMoves, 63);
      assert.equal(resumed.practice, 1);
      assert.equal(resumed.paint, 0);
    }
  }
}
async function reload() {
  const first = await shot('saved');
  assert.equal(first.bestSweep, 6);
  assert.equal(first.paint, 6);
  assert.equal(first.bestBalance, 485);
  assert.equal(first.sweep, 0);
  await tap('north');
  const direct = await shot('direct');
  assert.ok(direct.direct && !direct.bestSweep && !direct.paint);
  await tap('north');
  await tap('right');
  assert.equal((await state()).bestSweep, 0);
  await tap('left');
  await tap('west');
  assert.equal((await shot('guide')).guide, 1);
  for (const finish of [0, 3, 4, 5, 6]) {
    await tap('r');
    const pick = await state();
    assert.equal(pick.paint, finish);
    assert.equal(pick.guide, 1);
    assert.equal(pick.camera, first.camera);
    assert.equal(pick.bestSweep, 6);
    if (finish === 4) {
      await tap('east');
      await tap('right');
      await tap('left');
      assert.equal((await state()).paint, 4);
      await tap('west');
    }
  }
  await tap('east');
  if (reward) return streak(true);
  for (let j = 0; j < 3; j++) {
    await play(j ? 54 : 119, pedal);
    const view = await shot('finish-' + j);
    assert.equal(view.paint, 6);
    assert.ok(!view.sweep && view.bestSweep === 6);
    await play(3, { ...pedal, r: true });
  }
}
try {
  if (upgrade) {
    copyFileSync(join(ROOT, 'build/skybreak-044/skybreak.wasc'), file);
    await session(async () => {
      const jump = { ...pedal, west: true };
      await play(447, pedal);
      await play(147, jump);
      for (let i = 0; i < 8; i++) {
        await play(4, pedal);
        await play(8, jump);
      }
      await play(32, pedal);
      const s = await state();
      assert.equal(s.bestBalance, 471);
      assert.equal(s.bestSweep, undefined);
    });
  }
  copyFileSync(source, file);
  await session(streak);
  if (!video || reward) {
    key += 'reward-';
    await session(reload);
  }
} finally {
  rmSync(cache, { recursive: true, force: true });
}
