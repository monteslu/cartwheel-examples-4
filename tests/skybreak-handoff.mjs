// Take control at the crest, in flight, or just after a camera change.
// The demo's time and movement must survive the handoff exactly.
import assert from 'node:assert/strict';
import { mkdirSync } from 'node:fs';
import { join } from 'node:path';
import { readPng } from './lib/png.mjs';
import { call, openCart, ROOT } from './lib/romdev.mjs';

const gpu = process.argv[2] || 'webgpu';
const reel = process.argv[3] || 'whip';
const target = { start: 145, whip: 499, chase: 730, race: 96, cup: 215 }[reel];
assert.ok(target);
const index = reel === 'race' ? 1 : reel === 'cup' ? 2 : 0;
const tag = 'skybreak-handoff';
const dir = join(ROOT, 'out', tag);
mkdirSync(dir, { recursive: true });
const cart = await openCart('skybreak', { gpu, seed: 42, tag });
async function play(frames, pad = {}) {
  await call('input', { op: 'set', ports: [pad] }, cart.session);
  await cart.step(frames);
}
async function shot(name) {
  await cart.shot(join(dir, [reel, name, gpu].join('-') + '.png'));
  const s = await cart.state();
  const fields = ['shell.screen', 'game.demo', 'game.practice', 'game.phase', 'game.tick', 'game.camera',
    'game.distance', 'game.kick', 'game.frontLift', 'game.reviewing', 'game.replay'];
  console.log(name, ...fields.map(k => s[k]));
  return s;
}
async function descent(record) {
  const steps = [];
  const run = async (frames, pad = {}) => {
    if (record) steps.push({ frames, input: { ports: [pad] } });
    else await play(frames, pad);
  };
  await run(798); // Idle through the title and take over during the whip.
  const pedal = { south: true };
  await run(3, { west: true, ...pedal });
  await run(30, pedal);
  await run(10, { down: true, ...pedal });
  await run(42, pedal);
  for (const interval of [122, 165, 85]) {
    await run(3, { r: true, ...pedal });
    await run(interval, pedal);
  }
  if (record) {
    const frames = steps.reduce((n, s) => n + s.frames, 0);
    await call('frame', { op: 'video', steps, frames, path: join(dir, 'handoff-' + gpu + '.mp4') }, cart.session,
      { timeoutMs: 1200000 });
  }
  const s = await shot('descent');
  assert.equal(s['game.demo'], 0);
  assert.equal(s['game.practice'], 1);
  assert.equal(s['game.phase'], 1);
  assert.equal(s['game.camera'], 0);
  assert.equal(s['game.whips'], 1);
  assert.equal(s['game.trailPumps'], 1);
}
async function handoff() {
  await play(300);
  for (let i = 0; i < index; i++) {
    await play(1080);
    await play(300);
  }
  const t = (await cart.state())['game.tick'];
  assert.ok(t < target);
  await play(target - t);
  const a = await shot('demo');
  assert.equal(a['game.demo'], 1);
  assert.equal(a['game.tick'], target);
  if (reel === 'whip') assert.ok(Math.abs(a['game.kick']) > .5);
  await play(1, { west: true });
  const b = await shot('live');
  assert.equal(b['shell.screen'], 3);
  assert.equal(b['game.practice'], 1);
  assert.equal(b['game.demo'], 0);
  assert.equal(b['game.camera'], target < 245 ? 2 : target < 650 ? 0 : 1);
  for (const k of ['tick', 'route', 'x', 'kick', 'distance', 'velocity', 'speed', 'rival', 'cup', 'trail'])
    assert.equal(b['game.' + k], a['game.' + k], k);
  if (reel === 'whip') {
    // Only the instruments may change. Compare all 768,000 pixels
    // through the middle, including both bikes and the wind in the grass.
    const view = name => {
      const { rgb, w, h } = readPng(join(dir, [reel, name, gpu].join('-') + '.png'));
      assert.equal(w, 1920);
      assert.equal(h, 1080);
      return Buffer.from(rgb.subarray(320 * w * 3, 720 * w * 3));
    };
    assert.ok(view('live').equals(view('demo')), 'Camera or scene jumped on takeover');
  }
  // Keep holding the takeover button all the way through the landing.
  await play(reel === 'whip' ? 58 : 14, { west: true, south: true });
  const c = await shot('land');
  assert.equal(c['game.practice'], 1);
  assert.equal(c['game.phase'], 1);
  assert.equal(c['game.frontLift'], 0);
  assert.ok(c['game.distance'] > b['game.distance']);
  await play(4);
  await play(3, { r: true });
  const d = await shot('switch');
  assert.equal(d['game.camera'], (b['game.camera'] + 1) % 3);
  await play(25, { l: true });
  await play(38, { north: true });
  const e = await shot('review');
  assert.equal(e['game.replay'], 1);
  assert.equal(e['game.practice'], 1);
  assert.ok(e['game.tick'] < target);
  await play(3);
  await play(3, { east: true });
  await play(4);
  const f = await shot('back');
  assert.equal(f['game.replay'], 0);
  assert.equal(f['game.practice'], 1);
  assert.ok(f['game.tick'] > target);
}
try {
  if (process.argv.includes('--film') || process.argv.includes('--run'))
    await descent(process.argv.includes('--film'));
  else await handoff();
} finally {
  await cart.close();
}
