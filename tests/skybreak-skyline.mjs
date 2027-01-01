// One continuous run off the ridge. Link a whip and pump into a manual,
// ride up the bank, unlock both slides, then take the outer fork.
import assert from 'node:assert/strict';
import { mkdirSync } from 'node:fs';
import { call, openCart, ROOT } from './lib/romdev.mjs';
import { checkWorld } from './lib/skybreak-frame.mjs';
const gpu = process.argv[2] || 'webgpu',
  flag = k => process.argv.includes('--' + k);
const video = flag('video'),
  tour = flag('switch');
const camera = tour ? 0 : flag('shoulder') ? 1 : flag('chase') ? 2 : 0;
const root = ROOT + '/out/skybreak-skyline/';
mkdirSync(root, { recursive: true });
const key =
  root + (flag('hud') ? 'hud-' : 'clean-') + (tour ? 'tour' : ['helmet', 'shoulder', 'chase'][camera]) + '-';
const cart = await openCart('skybreak', { gpu, seed: 42, tag: 'skybreak-skyline' });
const pedal = { south: true },
  jump = { ...pedal, west: true },
  left = { ...pedal, left: true },
  right = { ...pedal, right: true };
const inside = { ...right, north: true },
  outside = { ...left, north: true },
  pump = { ...pedal, down: true };
const start = 264,
  end = start + 1080,
  steps = [];
let at = start;
async function state() {
  return Object.fromEntries(
    Object.entries(await cart.state())
      .filter(([k]) => k.startsWith('game.'))
      .map(([k, v]) => [k.slice(5), v]),
  );
}
async function play(n, pad = {}) {
  await call('input', { op: 'set', ports: [pad] }, cart.session);
  await cart.step(n);
}
async function ride(t, pad = pedal, inspect = true) {
  const frames = t - at;
  assert.ok(frames > 0);
  at = t;
  if (tour && [446, 702, 1005].includes(t)) pad = { ...pad, r: true };
  if (video) {
    steps.push({ frames, input: { ports: [pad] } });
    return;
  }
  await play(frames, pad);
  if (!inspect) return;
  const image = key + t + '-' + gpu + '.png';
  await cart.shot(image);
  checkWorld(image);
  const s = await state();
  assert.equal(s.camera, tour ? (t < 446 || t >= 1005 ? 0 : t < 702 ? 1 : 2) : camera);
  assert.equal(s.phase, 1);
  assert.equal(s.tick, t);
  console.log(
    t,
    ...[
      'distance',
      'x',
      'bankHeight',
      'trailAir',
      'kick',
      'manuals',
      'whips',
      'trailPumps',
      'skidCount',
      'drifts',
      'bestSlide',
      'bestBalance',
    ].map(k => Math.round(s[k] * 100) / 100),
  );
  return s;
}
try {
  await play(15);
  for (const key of [
    'south',
    'left',
    'up',
    'up',
    ...Array(camera).fill('r'),
    ...(flag('hud') ? [] : ['l']),
  ]) {
    await play(3, { [key]: true });
    await play(3);
  }
  await play(start + 1, pedal);
  const glance = (rx, ry) => ({ axes: { rx, ry } });
  const high = camera || tour ? glance(0.17, -0.25) : glance(-0.26, 0.14);
  const look = camera || tour ? glance(-0.52, -0.16) : glance(-0.44, 0.25);
  for (const t of [290, 346, 389, 415, 432, 443, 446]) await ride(t);
  await ride(450, jump);
  await ride(463);
  for (const t of [477, 496, 502]) await ride(t, { ...outside, ...high });
  await ride(515, { ...pedal, ...high });
  await ride(531);
  await ride(543, { ...jump, down: true });
  await ride(557, { ...jump, down: true });
  await ride(560, jump);
  await ride(573, jump);
  await ride(593, { ...jump, ...look });
  for (let i = 0; i < 8; i++) {
    const a = 597 + 12 * i,
      pan = i < 6 ? look : {};
    await ride(a, { ...pedal, ...pan }, i === 4);
    await ride(a + 8, { ...jump, ...pan }, i % 2 === 0 || i === 7);
  }
  await ride(702);
  await ride(724);
  await ride(806);
  await ride(836, right);
  await ride(850, right);
  const bank = await ride(866, inside);
  await ride(882, inside);
  await ride(888, inside);
  await ride(894, left);
  await ride(911, left);
  await ride(923);
  await ride(939, outside);
  await ride(955, outside);
  await ride(964, outside);
  const exit = await ride(969, right);
  await ride(989, right);
  await ride(1005);
  await ride(1019, { ...pedal, ...glance(-0.36, 0.22) });
  await ride(1052, { ...pedal, ...glance(-0.36, 0.22) });
  if (!video) {
    assert.ok(bank.bankHeight > 0.83 && bank.x > 2.32);
    assert.ok(exit.skidCount === 2 && exit.x < -2.08);
  }
  await ride(1107);
  await ride(1151);
  await ride(1174, left);
  await ride(1194, left);
  await ride(1197, jump);
  await ride(1212);
  const spin = camera ? glance(-0.64, -0.28) : glance(-0.28, 0.23);
  await ride(1231, { ...inside, ...spin });
  await ride(1246, { ...inside, ...spin });
  await ride(1258, { ...pedal, ...spin });
  await ride(1269);
  await ride(1294, pump);
  await ride(1316, pump);
  await ride(end);
  if (video)
    await call('frame', { op: 'video', frames: end - start, steps, path: key + gpu + '.mp4' }, cart.session);
  const s = await state();
  assert.equal(s.tick, end);
  assert.equal(s.phase, 1);
  assert.equal(s.camera, camera);
  assert.equal(s.bestBalance, 485);
  assert.equal(s.manuals, 1);
  assert.equal(s.drifts, 2);
  assert.equal(s.trailPumps, 2);
  assert.equal(s.whips, 2);
} finally {
  await cart.close();
}
