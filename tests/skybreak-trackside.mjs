// Park a long lens beside a lip, then watch the full history pass
// under it. Camera choices must leave the live run untouched.
import { strict as assert } from 'node:assert';
import { mkdirSync } from 'node:fs';
import { call, openCart, ROOT } from './lib/romdev.mjs';
import { checkWorld } from './lib/skybreak-frame.mjs';
const gpu = process.argv[2] || 'webgpu';
const flag = k => process.argv.includes('--' + k);
const jump = Number(process.argv.find(a => a.startsWith('--jump='))?.slice(7) ?? 2460);
const dir = ROOT + '/out/skybreak-trackside/';
mkdirSync(dir, { recursive: true });
const key = dir + 'pan-' + jump + '-';
const cart = await openCart('skybreak', { gpu, seed: 42, tag: 'skybreak-trackside' });
const pedal = { south: true };
async function play(frames, pad = {}) {
  if (!frames) return;
  await call('input', { op: 'set', ports: [pad] }, cart.session);
  await cart.step(frames);
}
async function tap(name) {
  await play(2, { [name]: true });
  await play(2);
}
async function read() {
  return Object.fromEntries(
    Object.entries(await cart.state())
      .filter(([k]) => k.startsWith('game.'))
      .map(([k, v]) => [k.slice(5), v]),
  );
}
async function shot(k, mode = 2) {
  const a = await read();
  const file = key + k + '-' + gpu + '.png';
  await cart.shot(file);
  console.log(k, a.tick, a.distance.toFixed(3), a.lens, a.trackside.toFixed(3), a.framing.toFixed(3));
  assert.equal(a.replay, 1);
  assert.equal(a.lens, mode);
  assert.equal(a.phase, 1);
  checkWorld(file);
  return a;
}
async function mountains() {
  for (let route = 0; route < 7; route++) {
    await tap('right');
    await play(191, pedal);
    await play(22, { ...pedal, l: true });
    const live = await read();
    assert.equal(live.route, route);
    assert.equal(live.replay, 1);
    assert.equal(live.trail, 1);
    await play(34, { north: true });
    await tap('r');
    await tap('r');
    await tap('l');
    const anchor = await shot('range-' + route);
    assert.equal(anchor.trackside, anchor.distance);
    await play(42, { north: true });
    const first = await shot('summit-' + route);
    assert.equal(first.tick, 0);
    await play(2, { west: true });
    await play(2 * live.tick);
    const last = await shot('end-' + route);
    assert.equal(last.tick, live.tick);
    for (const v of [first, last]) {
      for (const k of ['lensX', 'lensY', 'lensZ', 'trackside']) assert.equal(v[k], anchor[k]);
    }
    await play(1, pedal);
    const back = await read();
    assert.equal(back.replay, 0);
    assert.equal(back.velocity, live.velocity);
    assert.equal(back.distance, live.distance);
    assert.equal(back.practice, 0);
    await tap('east');
  }
}
async function jumpPass() {
  await play(jump + 160, pedal);
  await play(22, { ...pedal, l: true });
  const end = await read();
  assert.equal(end.tick, jump + 180);
  await play(61, { north: true });
  await play(1);
  await tap('r');
  await shot('zoom', 1);
  await tap('r');
  const anchor = await shot('guide');
  assert.equal(anchor.trackside, anchor.distance);
  const tripod = ({ lensX, lensY, lensZ }) => [lensX, lensY, lensZ];
  console.log('Lens', tripod(anchor));
  await tap('l');
  const clear = await shot('still');
  assert.equal(clear.replayHUD, 0);
  await play(69, { north: true });
  await play(2);
  const start = await read();
  assert.equal(start.tick, jump - 181);
  const frames = 2 * (end.tick - start.tick);
  if (flag('video')) {
    const steps = [
      { frames: 2, input: { ports: [{ west: true }] } },
      { frames: frames - 2, input: { ports: [{}] } },
    ];
    await call('frame', { op: 'video', frames, steps, path: key + gpu + '.mp4' }, cart.session);
  } else {
    await play(2, { west: true });
    for (let i = 0; i <= 360; i += 15) {
      if (i) await play(30);
      const s = await shot(start.tick + i + 1);
      assert.equal(s.tick, start.tick + i + 1);
      assert.equal(s.trackside, anchor.trackside);
      assert.deepEqual(tripod(s), tripod(anchor));
    }
  }
  assert.equal((await read()).replayRun, 0);
  await play(52, { left: true, up: true });
  const a = await shot('near');
  console.log('Near', tripod(a));
  assert.ok(a.trackside < anchor.trackside && a.framing < anchor.framing);
  await play(127, { right: true, down: true });
  const b = await shot('wide');
  assert.ok(b.trackside > anchor.trackside && b.framing > anchor.framing);
  await tap('r');
  await shot('orbit', 0);
  await play(1, pedal);
  const resumed = await read();
  assert.equal(resumed.replay, 0);
  assert.equal(resumed.lens, 0);
  for (const k of [
    'tick',
    'camera',
    'phase',
    'distance',
    'x',
    'tuck',
    'practice',
    'sweepMoves',
    'velocity',
    'paint',
  ])
    assert.equal(resumed[k], end[k], k);
  await play(20, pedal);
  assert.equal((await read()).tick, end.tick + 20);
}
try {
  await play(15);
  for (const k of ['south', 'left', 'up', 'up', 'l']) await tap(k);
  if (flag('mountains')) await mountains();
  else await jumpPass();
} finally {
  await cart.close();
}
