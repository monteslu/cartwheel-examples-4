// Race the guide using the same inputs for stills and movie. Only one
// right turn opens the passing line. Check the reward on the next ride.
import assert from 'node:assert/strict';
import { copyFileSync, mkdirSync, mkdtempSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { call, cartPath, openCart, ROOT } from './lib/romdev.mjs';
import { checkWorld } from './lib/skybreak-frame.mjs';

const gpu = process.argv[2] || 'webgpu';
const flag = k => process.argv.includes('--' + k);
const camera = flag('chase') ? 2 : flag('shoulder') ? 1 : 0;
const view = ['helmet', 'shoulder', 'chase'][camera];
const dir = ROOT + '/out/skybreak-breakaway/';
mkdirSync(dir, { recursive: true });
const key = dir + (flag('clean') ? 'clean-' : 'pass-') + view + '-';
const pedal = { south: true };
const tuck = { ...pedal, down: true };
const red = 1 << 12,
  gold = 2 << 12;
let cart;
async function run(fn) {
  cart = await openCart('skybreak', { gpu, seed: null, tag: 'skybreak-breakaway' });
  try {
    await play(15);
    for (const k of ['south', 'left', 'up', 'up']) await tap(k);
    await fn();
  } finally {
    await cart.close();
  }
}
async function play(frames, buttons = {}) {
  await call('input', { op: 'set', ports: [buttons] }, cart.session);
  await cart.step(frames);
}
async function tap(button) {
  await play(3, { [button]: true });
  await play(3);
}
async function state() {
  const values = await cart.state();
  return Object.fromEntries(
    Object.entries(values)
      .filter(([k]) => k.startsWith('game.'))
      .map(([k, v]) => [k.slice(5), v]),
  );
}
async function shot(name) {
  const file = key + name + '-' + gpu + '.png';
  await cart.shot(file);
  if (name !== 'guide') checkWorld(file);
  const r = await state();
  console.log(
    name,
    ...[
      'phase',
      'tick',
      'velocity',
      'x',
      'duelTime',
      'duelGap',
      'draft',
      'duelHold',
      'duelWins',
      'jerseys',
      'jersey',
    ].map(k => Math.round(100 * r[k]) / 100),
  );
  return r;
}
async function pass() {
  const move = [];
  let at = 0;
  const video = flag('video');
  async function to(t, keys = pedal) {
    const frames = t - at;
    at = t;
    if (video) {
      move.push({ frames, input: { ports: [keys] } });
      return;
    }
    await play(frames, keys);
    const s = await shot(t);
    assert.equal(s.phase, 1);
    assert.equal(s.tick, t);
    assert.equal(s.camera, camera);
    assert.equal(s.jersey, 0);
    return s;
  }
  for (let j = 0; j < camera; j++) await tap('r');
  if (flag('clean')) await tap('l');
  const menu = await shot('menu');
  assert.equal(menu.trail, 1);
  assert.equal(menu.route, 6);
  assert.equal(menu.jerseys, 0);
  if (!video && !flag('clean')) {
    await tap('west');
    assert.equal((await shot('guide')).guide, 1);
    await tap('east');
  }
  await play(1, pedal);
  await to(110);
  const live = await to(115, { ...pedal, up: true });
  const wake = await to(220, tuck);
  await to(268, tuck);
  const moveOut = await to(292, { ...tuck, right: true });
  await to(319, tuck);
  // Look left at the bars as the red jersey falls back.
  const glance = camera === 0 ? { ...tuck, axes: { rx: -0.46, ry: 0.048 } } : tuck;
  for (const t of [337, 355, 369, 386]) await to(t, glance);
  const clear = await to(410, glance);
  await to(422, glance);
  for (const t of [435, 444, 450, 455, 460, 465, 471, 478, 484, 492]) await to(t, tuck);
  const hold = await to(501, tuck);
  await to(537, tuck);
  const won = await to(582, tuck);
  for (const t of [617, 662, 683, 696, 711, 725, 737, 752, 802, 900]) await to(t);
  if (video) {
    await call('frame', { op: 'video', frames: 900, steps: move, path: key + gpu + '.mp4' }, cart.session);
  } else {
    assert.equal(live.duelTime, 1195);
    assert.ok(wake.draft > 0.85 && wake.duelGap > 4);
    assert.ok(moveOut.x > 0.5 && moveOut.duelLine < -0.45);
    assert.ok(Math.abs(clear.duelGap) < 1);
    assert.ok(hold.duelHold > 30 && hold.duelHold < 120 && hold.jerseys === 0);
    assert.ok(won.duelElapsed <= 600 && won.duelTime === 0 && won.duelWins === 1);
    assert.equal(won.jerseys, gold);
  }
  const end = await state();
  assert.equal(end.phase, 1);
  assert.equal(end.tick, 900);
  assert.equal(end.duelWins, 1);
  assert.equal(end.jerseys, gold);
  if (flag('finish')) {
    for (let i = 0; i < 13 && (await state()).phase === 1; i++) await play(1000, pedal);
    const finish = await shot('finish');
    assert.equal(finish.phase, 2);
    assert.equal(finish.duelWins, 1);
    assert.equal(finish.duelAttempts, 1);
    assert.equal(finish.trailFastest, finish.tick);
    assert.equal(finish.jerseys, gold);
    return;
  }
  if (!video) {
    await tap('east');
    assert.equal((await shot('podium')).jersey, 2);
    await tap('north');
    const separate = await shot('direct');
    assert.ok(separate.direct && !separate.jersey && separate.jerseys === gold);
    await play(111, pedal);
    await play(3, { ...pedal, up: true });
    await play(88, tuck);
    assert.ok((await shot('direct-hud')).duelTime > 0);
    await play(203, { north: true });
    const lost = await shot('red');
    assert.equal(lost.duelWins, 0);
    assert.equal(lost.duelTime, 0);
    assert.equal(lost.jerseys, gold);
    assert.ok(lost.duelGap > 39);
  }
}
// Take a later line to earn the red kit. End the session and try
// the quicker uphill line in the earned colours.
async function latePass() {
  await play(111, pedal);
  await play(5, { ...pedal, up: true });
  await play(235, tuck);
  await play(25, { ...tuck, right: true });
  await play(525, tuck);
  const s = await shot('late');
  assert.ok(s.duelWins === 1 && s.duelElapsed > 600 && s.jerseys === red);
  assert.equal(s.jersey, 0);
}
async function upgrade() {
  assert.equal((await state()).jersey, 1);
  await tap('r');
  await play(111, pedal);
  await play(5, { ...pedal, up: true });
  const wearing = await shot('worn');
  assert.equal(wearing.jersey, 1);
  assert.equal(wearing.jerseys, red);
  await play(153, tuck);
  await play(24, { ...tuck, right: true });
  await play(308, tuck);
  const won = await shot('upgrade');
  assert.equal(won.duelWins, 1);
  assert.equal(won.jersey, 1);
  assert.equal(won.jerseys, gold);
  await tap('east');
  assert.equal((await state()).jersey, 2);
}
async function reload() {
  const menu = await shot('reload');
  assert.equal(menu.jerseys, gold);
  assert.equal(menu.jersey, 2);
  assert.equal(menu.direct, 0);
  if (flag('finish')) assert.ok(menu.trailFastest > 11000);
  await tap('r');
  await play(1, pedal);
  await play(111, pedal);
  const rider = await shot('champion');
  assert.equal(rider.camera, 1);
  assert.equal(rider.jersey, 2);
  assert.equal(rider.duelAttempts, 0);
  await play(150, pedal);
  await shot('champion-bank');
}
const path = cartPath('skybreak'),
  cache = mkdtempSync(join(tmpdir(), 'skybreak-jerseys-'));
try {
  copyFileSync(path, join(cache, 'skybreak.wasc'));
  process.env.GROUNDSWELL_CART_DIR = cache;
  if (flag('upgrade')) {
    await run(latePass);
    await run(upgrade);
  } else await run(pass);
  if (!flag('video') && !flag('clean')) await run(reload);
} finally {
  rmSync(cache, { recursive: true, force: true });
}
