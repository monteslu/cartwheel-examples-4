// Balance the bike on its rear tyre, feather the jump button and
// ride out a second landing after going past the balance point.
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
const dir = ROOT + '/out/skybreak-balance/';
mkdirSync(dir, { recursive: true });
const key =
  dir +
  (flag('link') ? (flag('pan') ? 'orbit-' : 'link-') : '') +
  (flag('clean') ? 'clean-' : 'hold-') +
  view +
  '-';
const pedal = { south: true };
let cart;
async function run(fn) {
  cart = await openCart('skybreak', { gpu, seed: null, tag: 'skybreak-balance' });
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
  const s = await state();
  console.log(
    name,
    ...[
      'phase',
      'tick',
      'camera',
      'velocity',
      'frontLift',
      'rear',
      'balance',
      'manuals',
      'bestBalance',
      'washout',
      'jersey',
    ].map(k => Math.round(s[k] * 100) / 100),
  );
  return s;
}
const jump = { ...pedal, west: true };
const video = flag('video'),
  clean = flag('clean');
const gold = 2 << 12;

// One continuous run. Whip to the outside, unwind before the pump,
// balance across the drop, ride up the bank and hop back into the rut.
async function link() {
  const move = [];
  let at = 250;
  const orbit = flag('pan');
  for (let i = 0; i < camera; i++) await tap('r');
  if (clean) await tap('l');
  await play(251, pedal);
  const frame = async (t, buttons = pedal, show = true) => {
    const frames = t - at;
    at = t;
    assert.ok(frames > 0);
    if (video) {
      move.push({ frames, input: { ports: [buttons] } });
      return;
    }
    await play(frames, buttons);
    if (!show) return;
    const s = await shot(t);
    assert.equal(s.phase, 1);
    assert.equal(s.tick, t);
    assert.equal(s.camera, camera);
    return s;
  };
  const look = axes => (orbit ? { axes } : {});
  const otherSide = look(camera ? { rx: 0.53, ry: -0.28 } : { rx: -0.32, ry: 0.1 });
  const intoValley = look(camera ? { rx: 0.43, ry: -0.3 } : { rx: -0.47, ry: 0.31 });
  const line = look(camera ? { rx: -0.52, ry: -0.44 } : { rx: -0.31, ry: 0.13 });
  await frame(314);
  await frame(377);
  await frame(417);
  await frame(437);
  await frame(446);
  await frame(450, jump);
  await frame(463);
  const turn = { ...pedal, north: true, left: true, ...otherSide };
  await frame(477, turn);
  const whip = await frame(496, turn);
  await frame(502, turn);
  await frame(515, { ...pedal, ...otherSide });
  await frame(531);
  await frame(543, { ...jump, down: true });
  await frame(557, { ...jump, down: true });
  const rear = await frame(560, jump);
  await frame(573, jump);
  await frame(593, { ...jump, ...intoValley });
  for (let i = 0; i < 8; i++) {
    const a = 597 + 12 * i,
      pan = i < 6 ? intoValley : {};
    await frame(a, { ...pedal, ...pan }, i === 4);
    await frame(a + 8, { ...jump, ...pan }, i % 2 === 0 || i === 7);
  }
  await frame(702);
  const done = await frame(721);
  await frame(748);
  await frame(770);
  await frame(812, { ...pedal, right: true });
  await frame(836, { ...pedal, right: true });
  const bank = await frame(840);
  await frame(862);
  await frame(884);
  await frame(907, { ...pedal, ...line });
  await frame(930, { ...pedal, ...line });
  await frame(934, { ...jump, ...line });
  await frame(949, { ...pedal, ...line });
  await frame(966, { ...pedal, ...line });
  await frame(997);
  await frame(1040);
  await frame(1102);
  await frame(1150);
  if (video)
    await call('frame', { op: 'video', frames: 900, steps: move, path: key + gpu + '.mp4' }, cart.session);
  else {
    assert.ok(whip.kick < -0.92);
    assert.ok(rear.rear && rear.whips === 1 && rear.trailPumps === 1);
    assert.equal(done.manualEntry, 8); // WHIP_PUMP
    assert.equal(done.bestBalance, 485);
    assert.ok(bank.bankHeight > 0.5 && bank.x > 2);
  }
  const s = await state();
  assert.equal(s.tick, 1150);
  assert.equal(s.phase, 1);
  assert.equal(s.bestBalance, 485);
  assert.equal(s.manuals, 1);
  assert.equal(s.whips, 1);
  assert.equal(s.trailPumps, 1);
}

async function oldRide() {
  await play(111, pedal);
  await play(5, { ...pedal, up: true });
  const tuck = { ...pedal, down: true };
  await play(153, tuck);
  await play(24, { ...tuck, right: true });
  await play(308, tuck);
  const rider = await shot('earlier');
  assert.equal(rider.jerseys, gold);
  assert.equal(rider.bestBalance, undefined);
}
async function manual() {
  for (let i = 0; i < camera; i++) await tap('r');
  if (clean) await tap('l');
  const menu = await shot('menu');
  assert.equal(menu.trail, 1);
  assert.equal(menu.route, 6);
  assert.equal(menu.bestBalance, 0);
  assert.equal(menu.jerseys, flag('upgrade') ? gold : 0);
  if (!video && !clean) {
    await tap('west');
    assert.equal((await shot('guide')).guide, 1);
    await tap('east');
  }
  let at = 320;
  await play(at + 1, pedal);
  const steps = [];
  const to = async (t, buttons = pedal, inspect = true) => {
    const frames = t - at;
    assert.ok(frames > 0);
    at = t;
    if (video) {
      steps.push({ frames, input: { ports: [buttons] } });
      return;
    }
    await play(frames, buttons);
    if (!inspect) return;
    const s = await shot(t);
    assert.equal(s.phase, 1);
    assert.equal(s.tick, t);
    assert.equal(s.camera, camera);
    assert.equal(s.trail, 1);
    return s;
  };
  await to(359);
  await to(413);
  await to(446);
  await to(451, jump);
  await to(486, jump);
  await to(517, jump);
  await to(546, jump);
  const flight = await to(559, jump);
  const touchdown = await to(560, jump);
  await to(573, jump);
  const high = await to(593, jump);
  // Release for four frames, squeeze for eight. Keep the front
  // wheel up through the change of gradient without ever hopping.
  for (let i = 0; i < 8; i++) {
    const a = 597 + 12 * i;
    await to(a, pedal, i === 0 || i === 4);
    await to(a + 8, jump, i % 2 === 1);
  }
  const lowering = await to(710);
  const down = await to(721);
  await to(753);
  await to(792);
  // Keep pulling on the second landing. The fork should drop,
  // the previous best should stand and the bike should roll on.
  await to(796, jump);
  await to(817, jump);
  await to(842, jump);
  const highSide = await to(864, jump);
  await to(883, jump);
  const again = await to(900, jump);
  await to(960, jump);
  await to(1015);
  await to(1080);
  await to(1171);
  await to(1220);
  if (video) await call('frame', { op: 'video', frames: 900, steps, path: key + gpu + '.mp4' }, cart.session);
  else {
    assert.ok(flight.trailAir > 0 && !flight.rear && flight.frontLift > 0.24);
    assert.ok(touchdown.rear && !touchdown.trailAir && touchdown.balance > 0);
    assert.ok(high.frontLift > 0.7 && high.frontLift < 0.8);
    assert.ok(lowering.balance > 44 && lowering.rear && !lowering.manuals);
    assert.equal(down.trailJumps, 2);
    assert.ok(!down.rear && down.manuals === 1 && down.frontLift === 0 && down.newManual);
    assert.equal(down.bestBalance, 471);
    assert.ok(highSide.washout && highSide.overBalance);
    assert.ok(!again.rear && again.washout && again.velocity > 14);
  }
  const end = await state();
  assert.equal(end.tick, 1220);
  assert.equal(end.phase, 1);
  assert.equal(end.bestBalance, 471);
  assert.equal(end.manuals, 1);
  assert.equal(end.overBalance, 0);
  if (video) return;
  if (flag('finish')) {
    for (let i = 0; i < 15 && (await state()).phase === 1; i++) await play(1000, pedal);
    const finish = await shot('finish');
    assert.equal(finish.phase, 2);
    assert.equal(finish.manuals, 1);
    assert.equal(finish.trailFastest, finish.tick);
    assert.equal(finish.bestBalance, 471);
    return;
  }
  await tap('east');
  assert.equal((await shot('record')).bestBalance, 471);
  await tap('north');
  const direct = await shot('direct');
  assert.ok(direct.direct && !direct.bestBalance && !direct.jersey);
}
async function reload() {
  const menu = await shot('reload');
  assert.equal(menu.bestBalance, 471);
  assert.equal(menu.jerseys, flag('upgrade') ? gold : 0);
  if (flag('finish')) assert.ok(menu.trailFastest > 13000);
  await play(447, pedal);
  await play(3, jump);
  await play(171, pedal);
  const normal = await shot('tap');
  assert.ok(!normal.manuals && !normal.rear && normal.bestBalance === 471);
}
const path = cartPath('skybreak'),
  cache = mkdtempSync(join(tmpdir(), 'skybreak-balance-'));
try {
  const file = join(cache, 'skybreak.wasc');
  process.env.GROUNDSWELL_CART_DIR = cache;
  if (flag('upgrade')) {
    copyFileSync(
      process.env.SKYBREAK_PREVIOUS || join(ROOT, 'build/skybreak-before-balance/skybreak.wasc'),
      file,
    );
    await run(oldRide);
  }
  copyFileSync(path, file);
  await run(flag('link') ? link : manual);
  if (!video && !clean && !flag('link')) await run(reload);
} finally {
  rmSync(cache, { recursive: true, force: true });
}
