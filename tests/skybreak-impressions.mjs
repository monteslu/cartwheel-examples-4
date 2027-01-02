// Brake after the summit, wait for the short-lived grass sweep to
// clear, then look back down the rut at all three focal lengths.
import assert from 'node:assert/strict';
import { mkdirSync } from 'node:fs';
import { call, openCart, ROOT } from './lib/romdev.mjs';
import { checkWorld } from './lib/skybreak-frame.mjs';

const gpu = process.argv[2] || 'webgpu';
const midday = process.argv.includes('--midday');
const root = ROOT + '/out/skybreak-impressions/';
mkdirSync(root, { recursive: true });
const cart = await openCart('skybreak', { gpu, seed: 42, tag: 'skybreak-impressions' });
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
    s.pressedRoots,
    s.creasedRoots,
    s.treadContacts,
    s.treadSignature,
    s.memoryPages,
  );
  return s;
}
async function inspect() {
  await ride(15);
  for (const key of ['south', 'left', 'up', 'up', 'l']) await tap(key);
  if (midday) {
    await tap('west');
    assert.equal((await read()).guide, 1);
    await tap('right');
  }
  assert.equal((await read()).sunset, +!midday);
  await ride(103, pedal);
  const start = await sample('start');
  assert.ok(start.treadContacts > 0 && start.treadSignature);
  if (process.argv.includes('--branch')) {
    // End a ride off the low side. Find the original pre-input state
    // and branch away from the line we just rode.
    await ride(160, { ...pedal, left: true });
    const lost = await read();
    assert.equal(lost.phase, 4);
    await ride(1, brake);
    const crash = await read();
    assert.equal(crash.reviewing, 1);
    assert.ok(crash.tick > start.tick);
    const back = crash.tick - start.tick;
    await ride(Math.floor(back / 3), brake);
    await ride(back % 3, { left: true });
    const restored = await sample('rewound');
    for (const k of ['tick', 'distance', 'x', 'treadSignature', 'treadContacts'])
      assert.equal(restored[k], start[k], 'rewound ' + k);
    assert.equal(restored.practice, 1);
    assert.equal(restored.reviewing, 1);
    await ride(7, { right: true });
    const old = await read();
    assert.equal(old.tick, start.tick + 7);
    await ride(7, { left: true });
    await ride(8, { ...pedal, right: true });
    const fresh = await sample('branch');
    assert.equal(fresh.reviewing, 0);
    assert.equal(fresh.tick, old.tick);
    assert.ok(fresh.x > old.x);
    assert.notEqual(fresh.treadSignature, old.treadSignature);
    await ride(53, { east: true });
    const empty = await read();
    assert.equal(empty.tick, 0);
    assert.equal(empty.treadContacts, 0);
    assert.equal(empty.treadSignature, 0);
    return;
  }
  await ride(226, pedal);
  await ride(260, brake);
  const stopped = await sample('stop');
  assert.equal(stopped.velocity, 0);
  await tap('west', brake);
  const steps = Math.round((1.131 - (await read()).tilt) / .0235);
  await ride(Math.abs(steps), { ...brake, [steps > 0 ? 'down' : 'up']: true });
  await ride(134, { ...brake, left: true });
  await sample('behind', 1);
  await tap('south', brake);
  await sample('groove', 2);
  await tap('south', brake);
  await sample('close', 3);
  await ride(46, { ...brake, left: true });
  await sample('left', 3);
  await ride(92, { ...brake, right: true });
  await sample('right', 3);
  await ride(46, { ...brake, left: true });
  const ret = await sample('back', 3);
  assert.equal(stopped.distance, ret.distance);
  assert.equal(stopped.treadSignature, ret.treadSignature);
  assert.equal(stopped.treadContacts, ret.treadContacts);
  assert.ok(ret.creasedRoots > 0);
  await tap('west', brake);
  await ride(45, pedal);
  const live = await sample('again');
  assert.ok(live.velocity > 0 && live.distance > stopped.distance);
}
try {
  await inspect();
} finally {
  await cart.close();
}
