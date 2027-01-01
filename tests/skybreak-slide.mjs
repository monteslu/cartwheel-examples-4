// Brake on the shoulder, catch the slide, then cross the trail in the
// opposite direction. All four catches are part of a single descent.
import assert from 'node:assert/strict';
import { copyFileSync, mkdirSync, mkdtempSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { call, cartPath, openCart, ROOT } from './lib/romdev.mjs';
import { checkWorld } from './lib/skybreak-frame.mjs';

const gpu = process.argv[2] || 'webgpu';
const flag = k => process.argv.includes('--' + k);
const upgrade = flag('upgrade');
const full = flag('finish');
const tour = flag('switch');
const jump = tour || flag('whip');
const clean = flag('clean'),
  video = flag('video');
if (full && (video || clean)) throw new Error('--finish needs the results display and individual shots');
const camera = tour ? 0 : flag('chase') ? 2 : flag('shoulder') ? 1 : 0;
const path = cartPath('skybreak'),
  cache = mkdtempSync(join(tmpdir(), 'skybreak-slide-'));
const root = ROOT + '/out/skybreak-slide/';
mkdirSync(root, { recursive: true });
const shotType = tour ? 'tour' : (jump ? 'whip-' : '') + ['helmet', 'shoulder', 'chase'][camera];
const key = root + (clean ? 'clean-' : 'hud-') + shotType + '-';
const pedal = { south: true };
let cart;
async function play(frames, input = {}) {
  await call('input', { op: 'set', ports: [input] }, cart.session);
  await cart.step(frames);
}
async function tap(k) {
  await play(3, { [k]: true });
  await play(3);
}
async function state() {
  const fields = await cart.state();
  return Object.fromEntries(
    Object.entries(fields)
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
      'phase',
      'tick',
      'velocity',
      'x',
      'bankHeight',
      'drift',
      'driftCatch',
      'drifts',
      'skidCount',
      'skidTime',
      'skidChain',
      'bestSlide',
      'bestBalance',
      'treadGap',
      'seatedGap',
    ].map(k => Math.round(100 * s[k]) / 100),
  );
  return s;
}
async function run(fn) {
  cart = await openCart('skybreak', { gpu, seed: null, tag: 'skybreak-slide' });
  try {
    await play(15);
    for (const k of ['south', 'left', 'up', 'up']) await tap(k);
    await fn();
  } finally {
    await cart.close();
  }
}
async function turns() {
  for (let i = 0; i < camera; i++) await tap('r');
  if (clean) await tap('l');
  const menu = await state();
  assert.equal(menu.bestSlide, 0);
  assert.equal(menu.bestBalance, upgrade ? 471 : 0);
  assert.equal(menu.trail, 1);
  assert.equal(menu.camera, camera);
  if (!clean && !video) {
    await tap('west');
    assert.equal((await shot('guide')).guide, 1);
    await tap('east');
  }
  const steps = [];
  const start = 510;
  let at = start;
  await play(start + 1, pedal);
  const ride = async (t, input = pedal, see = true) => {
    const frames = t - at;
    at = t;
    assert.ok(frames > 0);
    if (tour && [673, 1125, 1376].includes(t)) input = { ...input, r: true };
    if (video) {
      steps.push({ frames, input: { ports: [input] } });
      return;
    }
    await play(frames, input);
    if (!see) return;
    const s = await shot(t);
    assert.equal(s.phase, 1);
    assert.equal(s.tick, t);
    assert.equal(s.camera, tour ? (t < 673 || t >= 1376 ? 0 : t < 1125 ? 1 : 2) : camera);
    if (!s.trailAir) assert.ok(s.seatedGap < 0.004, 'tyre lift at ' + t + ' was ' + s.seatedGap);
    return s;
  };
  const left = { ...pedal, left: true },
    right = { ...pedal, right: true };
  const inside = { ...right, north: true },
    outside = { ...left, north: true };
  await ride(532);
  await ride(598);
  await ride(661);
  await ride(673);
  await ride(724);
  await ride(768, right);
  await ride(777, inside);
  await ride(793, inside);
  const high = await ride(805, inside);
  const first = await ride(808, left);
  await ride(824, left);
  await ride(835);
  await ride(851, outside);
  const low = await ride(874, outside);
  const second = await ride(879, right);
  await ride(896, right);
  await ride(911);
  await ride(929, inside);
  await ride(947, inside);
  await ride(953, inside);
  await ride(958, inside);
  const bank = await ride(962, inside);
  await ride(963, left);
  await ride(965, left);
  const third = await ride(968, left);
  await ride(971, left);
  await ride(974, left);
  await ride(978, left);
  await ride(982, left);
  await ride(985);
  await ride(990);
  await ride(997, outside);
  await ride(1007, outside);
  await ride(1028, outside);
  const fourth = await ride(1032, right);
  await ride(1047, right);
  for (const t of [1063, 1095, 1115, 1125, 1156, 1172, 1205]) await ride(t);
  if (jump) {
    // Jump from the fast inside line. The guide takes the outer
    // shelf. Sweep the wheel away from the drop and pump on contact.
    await ride(1235);
    const takeoff = await ride(1238, { ...pedal, west: true });
    await ride(1252);
    const axes = tour || camera ? { rx: -0.71, ry: -0.085 } : { rx: -0.19, ry: 0.28 };
    const turn = { ...outside, axes };
    await ride(1267, turn);
    const high = await ride(1288, turn);
    await ride(1297, turn);
    await ride(1308, { ...pedal, axes });
    await ride(1321);
    const tuck = { ...pedal, down: true };
    await ride(1337, tuck);
    const landing = await ride(1352, tuck);
    await ride(1372, tuck);
    await ride(1376, tuck);
    await ride(1410, tuck);
    if (!video) {
      assert.equal(takeoff.trailAir, 3);
      assert.ok(high.trailAir && high.kick < -0.94);
      assert.equal(landing.trailAir, 0);
      assert.ok(!landing.washout && landing.trailPumps === 1 && landing.whips === 1);
    }
  } else {
    for (const t of [1237, 1274, 1312, 1352, 1410]) await ride(t);
  }
  if (video) await call('frame', { op: 'video', frames: 900, steps, path: key + gpu + '.mp4' }, cart.session);
  else {
    assert.ok(high.drift > 0.91 && high.driftCatch && !high.drifts);
    assert.ok(low.drift < -0.91 && low.x < -1.55);
    assert.ok(bank.bankHeight > 0.63 && bank.treadGap > 0.01);
    for (const [i, s] of [first, second, third, fourth].entries()) {
      assert.equal(s.skidCount, i + 1);
      assert.equal(s.drifts, i + 1);
      assert.equal(s.bestSlide, Math.round(10 * s.skidChain));
      assert.ok(!s.driftCatch);
    }
  }
  const finish = await state();
  assert.equal(finish.phase, 1);
  assert.equal(finish.tick, start + 900);
  assert.equal(finish.camera, camera);
  if (jump) assert.ok(!finish.washout && finish.trailPumps === 1 && finish.whips === 1);
  assert.ok(!finish.skidTime && finish.skidCount === 4 && finish.bestSlide > 440 && finish.bestSlide < 465);
  if (full) {
    await play(13500 - finish.tick, pedal);
    const end = await shot('finish');
    assert.equal(end.phase, 2);
    assert.ok(end.tick > 13200 && end.tick < 13500);
    assert.equal(end.crownTrail, end.tick);
    assert.equal(end.bestSlide, finish.bestSlide);
    assert.equal(end.drifts, 4);
    await play(5);
    await play(24, pedal);
    const restart = await shot('restart');
    assert.equal(restart.phase, 1);
    assert.equal(restart.drifts + restart.skidCount + restart.skidTime, 0);
    assert.equal(restart.bestSlide, end.bestSlide);
    // Keep steering towards the cliff after the first drop. Recovery
    // must never carry over a live chain or erase a saved record.
    await play(309, pedal);
    await play(148, left);
    const fall = await shot('edge');
    assert.equal(fall.phase, 4);
    assert.ok(fall.approach > 0);
    await tap('down');
    const retry = await shot('retry');
    assert.equal(retry.waiting, 1);
    assert.equal(retry.practice, 1);
    assert.equal(retry.tick, fall.approach);
    assert.equal(retry.bestSlide, end.bestSlide);
    assert.equal(retry.skidCount + retry.skidTime, 0);
  }
  return finish.bestSlide;
}
try {
  const file = join(cache, 'skybreak.wasc');
  process.env.GROUNDSWELL_CART_DIR = cache;
  if (upgrade) {
    // Save a rear-wheel balance in the published 0.42.0, then mount the
    // current cartridge on the same persistent storage, with no seed.
    copyFileSync(join(ROOT, 'build/skybreak-042/skybreak.wasc'), file);
    await run(async () => {
      const jump = { ...pedal, west: true };
      await play(447, pedal);
      await play(147, jump);
      for (let i = 0; i < 8; i++) {
        await play(4, pedal);
        await play(8, jump);
      }
      await play(32, pedal);
      assert.equal((await state()).bestBalance, 471);
    });
  }
  copyFileSync(path, file);
  await run(turns);
  if (!video && !clean)
    await run(async () => {
      const again = await shot('again');
      assert.equal(again.bestBalance, upgrade ? 471 : 0);
      assert.ok(again.bestSlide > 440 && again.bestSlide < 465);
      await tap('north');
      const direct = await shot('direct');
      assert.ok(direct.direct && !direct.bestSlide && !direct.bestBalance);
      await tap('north');
      assert.equal((await state()).bestSlide, again.bestSlide);
    });
} finally {
  rmSync(cache, { recursive: true, force: true });
}
