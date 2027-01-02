// Sweep the skyline at all three focal lengths while stopped at real
// points of the descent. Also check that revisiting the route attaches
// the same landscape after the city has gone out of view.
import assert from 'node:assert/strict';
import { mkdirSync } from 'node:fs';
import { call, openCart, ROOT } from './lib/romdev.mjs';
import { checkWorld } from './lib/skybreak-frame.mjs';

const gpu = process.argv[2] || 'webgpu';
const all = process.argv.includes('--full');
const midday = process.argv.includes('--midday');
const root = ROOT + '/out/skybreak-divide/';
mkdirSync(root, { recursive: true });
const cart = await openCart('skybreak', { gpu, seed: 42, tag: 'skybreak-divide' });
const brake = { north: true },
  pedal = { south: true };
async function ride(frames, pad = {}) {
  if (frames < 1) return;
  await call('input', { op: 'set', ports: [pad] }, cart.session);
  await cart.step(frames);
}
async function tap(key, base = {}) {
  await ride(3, { ...base, [key]: true });
  await ride(3, base);
}
async function read() {
  return Object.fromEntries(
    Object.entries(await cart.state())
      .filter(([k]) => k.startsWith('game.'))
      .map(([k, v]) => [k.slice(5), v]),
  );
}
async function sample(key, level = 0) {
  const s = await read();
  assert.equal(s.route, 6);
  assert.equal(s.mode, 5);
  assert.equal(s.phase, 1);
  assert.equal(s.scope, level);
  assert.ok(s.memoryPages > 0 && s.memoryPages < 16384, 'Exceeded 1 GiB cart memory');
  const file = root + (midday ? 'day-' : 'view-') + key + '-' + gpu + '.png';
  await cart.shot(file);
  if (level < 2) checkWorld(file);
  console.log(
    key,
    s.tick,
    Math.round(s.distance),
    s.scope,
    s.tilt.toFixed(4),
    s.pan.toFixed(4),
    s.velocity.toFixed(2),
    s.memoryPages,
  );
  return s;
}
async function survey(key, turn) {
  await ride(260, brake);
  const stopped = await sample(key + '-stop');
  assert.equal(stopped.velocity, 0);
  const still = s => {
    assert.equal(s.distance, stopped.distance);
    assert.equal(s.x, stopped.x);
    assert.equal(s.velocity, 0);
    assert.equal(s.duelAttempts, 0);
  };
  await tap('west', brake);
  const frames = Math.round(((await read()).tilt + 0.037) / 0.0235);
  await ride(Math.abs(frames), { ...brake, [frames > 0 ? 'up' : 'down']: true });
  await ride(Math.abs(turn), { ...brake, [turn < 0 ? 'left' : 'right']: true });
  still(await sample(key + '-wide', 1));
  await tap('south', brake);
  still(await sample(key + '-three', 2));
  await tap('south', brake);
  for (const i of [0, 1, 2]) {
    if (i) await ride(48, { ...brake, right: true });
    still(await sample(key + '-seven-' + i, 3));
  }
  if (key === 'summit' && process.argv.includes('--valley')) {
    // The course loses altitude through the frame. Follow the arc from
    // the river past the inner districts at the foot of the headland.
    await ride(58, { ...brake, down: true });
    for (let i = 0; i < 7; ++i) {
      if (i) await ride(49, { ...brake, right: true });
      still(await sample('basin-' + i, 3));
    }
    await tap('south', brake);
    still(await sample('basin', 1));
  }
  await ride(87, pedal);
  const rolling = await sample(key + '-resume');
  assert.ok(rolling.velocity > 0 && rolling.distance > stopped.distance);
}

try {
  await ride(15);
  for (const key of ['south', 'left', 'up', 'up', 'l']) await tap(key);
  if (midday) {
    await tap('west');
    assert.equal((await read()).guide, 1);
    await tap('right');
  }
  assert.equal((await read()).sunset, +!midday);
  await ride(103, pedal);
  await sample('start');
  await ride(350, pedal);
  await survey('summit', -21);
  if (all) {
    for (const [tick, pan] of [
      [1800, -42],
      [5835, -71],
      [10686, -59],
      [13266, -62],
    ]) {
      await ride(tick - (await read()).tick, pedal);
      await sample('ride-' + tick);
      await survey('mile-' + tick, pan);
    }
  }
  await tap('east');
  await tap('right');
  assert.equal((await read()).route, 0);
  await tap('left');
  await ride(103, pedal);
  await sample('return');
} finally {
  await cart.close();
}
