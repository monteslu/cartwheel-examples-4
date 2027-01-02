// Inspect the paths, trees and spectators from a stopped bike and
// verify that the spectators move while the controls are at rest.
import { strict as assert } from 'node:assert';
import { mkdirSync } from 'node:fs';
import { call, openCart, ROOT } from './lib/romdev.mjs';
import { readPng } from './lib/png.mjs';
import { checkWorld } from './lib/skybreak-frame.mjs';
const gpu = process.argv[2] || 'webgpu';
const cart = await openCart('skybreak', { gpu, seed: 42, tag: 'skybreak-ridgewalk' });
const root = ROOT + '/out/skybreak-ridgewalk/';
mkdirSync(root, { recursive: true });
const brake = { north: true },
  pedal = { south: true };
async function play(n, pad = {}) {
  if (!n) return;
  await call('input', { op: 'set', ports: [pad] }, cart.session);
  await cart.step(n);
}
async function tap(k, held = {}) {
  await play(3, { ...held, [k]: true });
  await play(3, held);
}
async function read() {
  return Object.fromEntries(
    Object.entries(await cart.state())
      .filter(([k]) => k.startsWith('game.'))
      .map(([k, x]) => [k.slice(5), x]),
  );
}
const file = k => root + k + '-' + gpu + '.png';
async function view(k, scope, s) {
  const a = await read();
  console.log(k, a.tick, a.distance.toFixed(4), a.scope, a.pan.toFixed(3), a.tilt.toFixed(3));
  if (k.endsWith('crest')) {
    console.log('City', a.cityUnique, 'vertices for', a.cityCorners, 'corners,', a.memoryPages, 'pages');
    assert.ok(a.cityUnique > 0 && a.cityUnique < a.cityCorners);
    assert.equal(a.cityCorners % 3, 0);
  }
  assert.equal(a.phase, 1);
  assert.equal(a.route, 6);
  assert.equal(a.trail, 1);
  assert.equal(a.velocity, 0);
  assert.equal(a.scope, scope);
  assert.equal(a.distance, s);
  await cart.shot(file(k));
  if (scope < 2) checkWorld(file(k));
}
async function aim(x, y) {
  const v = await read();
  const rate = 0.0235 / [1, 1, 3, 7][v.scope];
  const sx = Math.round((x - v.pan) / rate),
    sy = Math.round((y - v.tilt) / rate);
  await play(Math.abs(sx), { ...brake, [sx > 0 ? 'right' : 'left']: true });
  await play(Math.abs(sy), { ...brake, [sy > 0 ? 'down' : 'up']: true });
}
// Track the hand above the white sleeve. In the still view, neither
// moving grass nor the static head behind it should count as a wave.
function waveX(shot) {
  const { w, h, rgb } = readPng(file(shot));
  assert.deepEqual([w, h], [1920, 1080]);
  let total = 0,
    samples = 0;
  for (let y = 198; y < 298; y++)
    for (let x = 902; x < 1068; x++) {
      const i = 3 * (y * w + x);
      if (rgb[i] > 32 && rgb[i] > rgb[i + 1] * 1.17 && rgb[i + 2] < 65) {
        total += x;
        samples++;
      }
    }
  assert.ok(samples > 100, 'No raised hand');
  return total / samples;
}
try {
  await play(15);
  for (const k of ['south', 'left', 'up', 'up', 'l']) await tap(k);
  const tread = process.argv.includes('--tread');
  const city = process.argv.includes('--city');
  const midday = process.argv.includes('--midday');
  if (midday) {
    for (const key of ['west', 'right']) await tap(key);
    assert.equal((await read()).sunset, 0);
  }
  await play(city ? 553 : tread ? 1242 : 1763, pedal);
  await play(183, brake);
  const { distance: s } = await read();
  await tap('west', brake);
  if (city) {
    const prefix = midday ? 'noon-' : 'city-';
    await aim(-0.46, 0.41);
    await view(prefix + 'crest', 1, s);
    await tap('south', brake);
    for (const [k, x, y] of [
      ['arc', 0.16, 0.31],
      ['river', -0.36, 0.61],
      ['canyon', -0.69, 0.81],
      ['park', -1.13, 0.64],
      ['market', -1.62, 0.63],
      ['north', -2.18, 0.54],
    ]) {
      await aim(x, y);
      await view(prefix + k, 2, s);
    }
    await tap('south', brake);
    for (const [id, x, y] of [
      ['quays', -0.305, 0.797],
      ['roofs', -1.09, 0.612],
      ['clock', -0.628, 0.691],
      ['fork', -0.5, 0.52],
      ['spires', -0.31, 0.58],
      ['cliff', -0.072, 0.34],
    ]) {
      await aim(x, y);
      await view(prefix + id, 3, s);
      if (id === "clock") {
        await play(48, brake);
        await view(prefix + "commute", 3, s);
      }
    }
  } else if (tread) {
    // Stop near the open fork. Use the player’s own Lookout controls
    // to follow the groove from its distant shoulder to the front tyre.
    assert.ok(s > 118 && s < 152);
    await aim(-0.51, 0.71);
    await view('fork', 1, s);
    await tap('south', brake);
    await aim(-1.11, 0.54);
    await view('outer', 2, s);
    await aim(0, 0.79);
    await view('rut', 2, s);
    await aim(0.12, 1.24);
    await view('earth', 2, s);
    await tap('south', brake);
    await aim(-0.02, 1.37);
    await view('gravel', 3, s);
    await aim(-0.46, 1.29);
    await view('edge', 3, s);
  } else {
    await aim(1.04, -0.098);
    await view('hill', 1, s);
    await tap('south', brake);
    for (const [i, x] of [0.77, 1.08, 1.39, 1.7].entries()) {
      await aim(x, -0.067);
      await view('line-' + i, 2, s);
    }
    await tap('south', brake);
    await aim(1.13, -0.107);
    await view('near', 3, s);
    await play(16, brake);
    await view('wave', 3, s);
    await play(15, brake);
    await view('later', 3, s);
    const hands = ['near', 'wave', 'later'].map(waveX);
    console.log('Wave', hands);
    assert.ok(Math.max(...hands) - Math.min(...hands) > 14);
    await aim(0.95, -0.05);
    await view('tree', 3, s);
  }
  await play(87, pedal);
  const resumed = await read();
  assert.equal(resumed.scope, 0);
  assert.ok(resumed.velocity > 0 && resumed.distance > s);
} finally {
  await cart.close();
}
