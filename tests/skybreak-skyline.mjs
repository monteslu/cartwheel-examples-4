// One continuous run off the ridge. Link a whip and pump into a manual,
// ride up the bank, unlock both slides, then take the outer fork.
import assert from 'node:assert/strict';
import { mkdirSync } from 'node:fs';
import { call, openCart, ROOT } from './lib/romdev.mjs';
import { skyline } from './lib/skybreak-skyline.mjs';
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
const pedal = { south: true };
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
  await skyline(ride, camera, tour);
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
