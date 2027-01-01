// Direct steering, from route selection to the first uncorrected turn.
// Down restores the approach and the original steering setting.
import assert from 'node:assert/strict';
import { mkdirSync, mkdtempSync, copyFileSync, rmSync, readFileSync } from 'node:fs';
import { openCart, ROOT, call, cartPath } from './lib/romdev.mjs';
import { checkWorld } from './lib/skybreak-frame.mjs';
const gpu = process.argv[2] || 'webgpu';
const root = ROOT + '/out/gate/skybreak/';
mkdirSync(root, { recursive: true });
const flag = k => process.argv.includes('--' + k);
const upgrade = flag('upgrade'),
  full = flag('finish') || upgrade;
const cartridge = cartPath('skybreak');
// The short line climbs the bank, dives to the river side of the
// first split and rejoins at the next lip.
const rim = flag('rim');
const tape = readFileSync(ROOT + '/tests/skybreak-' + (rim ? 'rim' : 'direct') + '.inputs', 'utf8').trim();
const camera = flag('chase') ? 2 : flag('shoulder') ? 1 : 0;
const view = ['helmet', 'shoulder', 'chase'][camera];
let cart;
async function power(fn) {
  cart = await openCart('skybreak', { gpu, seed: full ? null : 42, tag: 'skybreak-direct' });
  try {
    return await fn();
  } finally {
    await cart.close();
  }
}
async function select() {
  await play(15);
  for (const key of ['south', 'left', 'up', 'up']) await tap(key);
}
const pedal = { south: true };
async function play(n, input = {}) {
  await call('input', { op: 'set', ports: [input] }, cart.session);
  await cart.step(n);
}
async function tap(name) {
  await play(3, { [name]: true });
  await play(3);
}
async function shot(name) {
  const file = root + 'direct-' + name + '-' + gpu + '.png';
  await cart.shot(file);
  if (name !== 'guide') checkWorld(file);
  const debug = await cart.state();
  const r = Object.fromEntries(
    Object.entries(debug)
      .filter(([k]) => k.startsWith('game.'))
      .map(([k, v]) => [k.slice(5), v]),
  );
  console.log(
    name,
    ...[
      'phase',
      'direct',
      'tick',
      'distance',
      'x',
      'slide',
      'approach',
      'camera',
      'trailBest',
      'trailFastest',
    ].map(k => Math.round(100 * r[k]) / 100),
  );
  return r;
}
async function checkFall() {
  await select();
  const menu = await shot('assist');
  assert.equal(menu.mode, 5);
  assert.equal(menu.direct, 0);
  await tap('north');
  const direct = await shot('menu');
  assert.equal(direct.direct, 1);
  assert.equal(direct.trail, 1);
  await tap('west');
  assert.equal((await shot('guide')).guide, 1);
  await tap('east');
  await tap('right');
  const next = await shot('next');
  assert.equal(next.route, 0);
  assert.equal(next.direct, 1);
  await tap('left');
  await tap('north');
  assert.equal((await cart.state())['game.direct'], 0);
  await tap('north');
  assert.equal((await cart.state())['game.direct'], 1);
  await play(1, pedal);
  let at = 0;
  for (const t of [
    26, 112, 177, 241, 278, 342, 398, 449, 490, 518, 584, 680, 739, 888, 998, 1109, 1200, 1506, 1644, 1802,
    1860, 1886,
  ]) {
    await play(t - at, pedal);
    const r = await shot('drift-' + t);
    assert.equal(r.direct, 1);
    assert.equal(r.tick, t);
    assert.equal(r.phase, 1);
    at = t;
  }
  await play(82, pedal);
  const fall = await shot('fall');
  assert.equal(fall.phase, 4);
  assert.equal(fall.missed, 0);
  assert.ok(fall.approach > 0);
  await tap('down');
  const retry = await shot('retry');
  assert.equal(retry.tick, fall.approach);
  assert.equal(retry.waiting, 1);
  assert.equal(retry.direct, 1);
  assert.equal(retry.practice, 1);
  await play(36, { south: true, right: true });
  const recovered = await shot('recover');
  assert.equal(recovered.phase, 1);
  assert.ok(recovered.x > retry.x);
  await tap('east');
  assert.equal((await shot('back')).direct, 1);
  await tap('north');
  const auto = await shot('original');
  assert.equal(auto.direct, 0);
  assert.equal(auto.trailFastest, menu.trailFastest);
}
// Replay only controller actions. Run length encoding keeps the windows
// small enough to look at and use directly for a matching recording.
function runs(line) {
  let end = cart.frame;
  return Array.from(line.matchAll(/(.)\1*/g), ([run]) => {
    const frame = end,
      buttons = ['south'];
    end += run.length;
    if (/[LlA]/.test(run)) buttons.push('left');
    if (/[RrB]/.test(run)) buttons.push('right');
    if (/[l_r]/.test(run)) buttons.push('down');
    if (/[A^B]/.test(run)) buttons.push('west');
    return { frame, until: end, buttons };
  });
}
async function ride() {
  await select();
  assert.equal((await cart.state())['game.direct'], 0);
  await tap('north');
  for (let j = 0; j < camera; j++) await tap('r');
  if (flag('clean')) await tap('l');
  const start = await shot(view + '-start');
  assert.equal(start.camera, camera);
  assert.equal(start.direct, 1);
  assert.equal(start.trailFastest, 0);
  await play(1, pedal);
  let at = 0;
  async function to(t) {
    while (at < t) {
      const end = Math.min(t, at + 910);
      await cart.timeline(runs(tape.slice(at, end)), cart.frame + end - at);
      at = end;
    }
  }
  if (full) {
    for (const t of [
      117, 490, 888, 1378, 1826, 1968, 2170, 2436, 2681, 2870, 3357, 4053, 4618, 5070, 5610, 6037, 6330, 7250,
      7738, 8469, 8841, 9143, 9520, 9972, 10682, 11316, 11977, 12468, 13149,
    ]) {
      await to(t);
      const r = await shot('run-' + t);
      assert.equal(r.phase, 1);
      assert.equal(r.direct, 1);
      assert.equal(r.tick, t);
      assert.ok(Math.abs(r.x) < 0.64);
    }
    await to(tape.length);
    await play(48);
    const end = await shot('finish');
    assert.equal(end.phase, 2);
    assert.equal(end.direct, 1);
    // The target's libm crosses the last 14 cm one tick earlier than
    // the native generator. Compare against the WASI simulation.
    assert.equal(end.tick, 13222);
    assert.equal(end.trailJumps, 28);
    assert.equal(end.trailPumps, 26);
    assert.equal(end.trailBest, 14);
    assert.equal(end.trailFastest, end.tick);
    assert.equal(end.crownTrail, start.crownTrail);
    await tap('east');
    const menu = await shot('record');
    assert.equal(menu.trailFastest, end.tick);
    assert.equal(menu.trailBest, end.trailBest);
    await tap('north');
    assert.equal((await shot('assisted')).trailFastest, start.crownTrail);
    return end;
  }
  const first = +(process.argv.find(x => x.startsWith('--from='))?.slice(7) || (rim ? 852 : 1760));
  assert.ok(first >= 0 && first + 900 <= tape.length);
  await to(first);
  if (flag('video')) {
    const steps = runs(tape.slice(first, first + 900)).map(({ frame, until, buttons }) => ({
      frames: until - frame,
      input: { ports: [Object.fromEntries(buttons.map(b => [b, true]))] },
    }));
    await call(
      'frame',
      { op: 'video', frames: 900, steps, path: root + 'direct-' + view + '-' + gpu + '.mp4' },
      cart.session,
    );
    const clip = await shot(view + '-ride');
    assert.equal(clip.tick, first + 900);
    assert.equal(clip.phase, 1);
    if (rim) assert.equal(clip.longest, 4);
  } else {
    const interval = +(process.argv.find(x => x.startsWith('--every='))?.slice(8) || 30);
    for (let i = 0; i <= 900; i += interval) {
      await to(first + i);
      const step = await shot(view + '-' + at);
      assert.equal(step.tick, at);
      assert.equal(step.phase, 1);
      if (rim && at === 972) assert.ok(step.x > 1.6 && step.bankHeight > 0.1);
      if (rim && at === 1362) assert.ok(step.x < -4.2);
    }
  }
}
if (full) {
  const cache = mkdtempSync(root + 'direct-save-');
  const scratch = cache + '/skybreak.wasc';
  process.env.GROUNDSWELL_CART_DIR = cache;
  try {
    let saved = 0;
    if (upgrade) {
      copyFileSync(ROOT + '/build/skybreak-before-direct/skybreak.wasc', scratch);
      await power(async () => {
        await select();
        await play(13400, pedal);
        const r = await cart.state();
        assert.equal(r['game.phase'], 2);
        saved = r['game.crownTrail'];
        assert.ok(saved > 13000);
        console.log('previous', saved);
      });
    }
    copyFileSync(cartridge, scratch);
    const record = await power(ride);
    await power(async () => {
      await select();
      const assisted = await shot('reload');
      assert.equal(assisted.direct, 0);
      assert.equal(assisted.trailFastest, saved);
      await tap('north');
      const direct = await shot('load');
      assert.equal(direct.direct, 1);
      assert.equal(direct.trailFastest, record.tick);
      assert.equal(direct.trailBest, record.trailBest);
      assert.equal(direct.crownTrail, saved);
    });
  } finally {
    rmSync(cache, { recursive: true, force: true });
  }
} else await power(rim || flag('ride') || flag('video') ? ride : checkFall);
