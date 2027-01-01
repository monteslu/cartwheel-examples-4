// Ride the outer line at the first split. See the city under the front
// wheel, swing the back tyre towards the other rut, then tuck into the merge.
import assert from 'node:assert/strict';
import { mkdirSync } from 'node:fs';
import { call, openCart, ROOT } from './lib/romdev.mjs';
import { checkWorld } from './lib/skybreak-frame.mjs';

const gpu = process.argv[2] || 'webgpu';
const flag = k => process.argv.includes('--' + k);
const video = flag('video');
// Tap Camera before the jump, after landing and before the merge.
const tour = flag('switch');
const camera = tour ? 0 : flag('chase') ? 2 : flag('shoulder') ? 1 : 0;
const root = ROOT + '/out/skybreak-highland/';
mkdirSync(root, { recursive: true });
const file = root + (tour ? 'tour' : ['helmet', 'shoulder', 'chase'][camera]) + (flag('hud') ? '-hud-' : '-');
const pedal = { south: true };
const tuck = { ...pedal, down: true };
const cart = await openCart('skybreak', { gpu, seed: 42, tag: 'skybreak-highland' });
const state = async () => {
  const values = await cart.state();
  return Object.fromEntries(
    Object.entries(values)
      .filter(([k]) => k.startsWith('game.'))
      .map(([k, v]) => [k.slice(5), v]),
  );
};
async function play(frames, pad = {}) {
  await call('input', { op: 'set', ports: [pad] }, cart.session);
  await cart.step(frames);
}
const start = 900,
  end = start + 900,
  steps = [];
let at = start;
async function ride(t, pad = pedal) {
  const frames = t - at;
  assert.ok(frames > 0);
  at = t;
  if (tour && [1110, 1314, 1560].includes(t)) pad = { ...pad, r: true };
  if (video) {
    steps.push({ frames, input: { ports: [pad] } });
    return;
  }
  await play(frames, pad);
  const image = file + t + '-' + gpu + '.png';
  await cart.shot(image);
  checkWorld(image);
  const s = await state();
  assert.equal(s.camera, tour ? (t < 1110 || t >= 1560 ? 0 : t < 1314 ? 1 : 2) : camera);
  assert.equal(s.phase, 1);
  assert.equal(s.trail, 1);
  assert.equal(s.tick, t);
  console.log(
    t,
    ...[
      'distance',
      'x',
      'velocity',
      'trailAir',
      'kick',
      'whips',
      'trailPumps',
      'streak',
      'rival',
      'guideHeight',
    ].map(k => Math.round(s[k] * 100) / 100),
  );
  return s;
}

try {
  await play(15);
  const buttons = ['south', 'left', 'up', 'up', ...Array(camera).fill('r')];
  if (!flag('hud')) buttons.push('l');
  for (const key of buttons) {
    await play(3, { [key]: true });
    await play(3);
  }
  await play(start + 1, pedal);
  assert.equal((await state()).tick, start);
  const glance = { ...pedal, axes: camera ? { rx: 0.52, ry: -0.33 } : { rx: -0.39, ry: 0.19 } };
  for (const t of [926, 970, 1020, 1053]) await ride(t, glance);
  await ride(1110);
  await ride(1132, { ...pedal, left: true });
  await ride(1152, { ...pedal, left: true });
  const pop = await ride(1155, { ...pedal, west: true });
  await ride(1169);
  const yaw = tour || camera ? { rx: -0.63, ry: -0.33 } : { rx: -0.26, ry: 0.32 };
  const swing = { ...pedal, north: true, right: true, axes: yaw };
  await ride(1187, swing);
  const apex = await ride(1204, swing);
  await ride(1215, { ...pedal, axes: yaw });
  await ride(1225);
  const seat = await ride(1254, tuck);
  for (const t of [1284, 1314, 1348]) await ride(t, tuck);
  await ride(1351, { ...pedal, west: true });
  await ride(1367);
  await ride(1387);
  for (const t of [1404, 1434, 1468, 1494, 1528]) await ride(t, tuck);
  const merge = await ride(1560, tuck);
  for (const t of [1593, 1627, 1663, 1705, 1757, end]) await ride(t, pedal);
  if (video)
    await call('frame', { op: 'video', frames: end - start, steps, path: file + gpu + '.mp4' }, cart.session);
  if (pop) {
    assert.ok(pop.trailAir && pop.x < -1.66);
    assert.ok(apex.kick > 0.92 && apex.x < -2.42);
    assert.ok(!seat.trailAir && seat.x < -2.85 && seat.whips === 1 && seat.trailPumps === 1);
    assert.ok(Math.abs(merge.x) < 1.05);
  }
  const finish = await state();
  assert.equal(finish.tick, end);
  assert.equal(finish.phase, 1);
  assert.equal(finish.whips, 1);
  assert.equal(finish.camera, camera);
  assert.ok(finish.trailPumps >= 1 && !finish.washout);
} finally {
  await cart.close();
}
