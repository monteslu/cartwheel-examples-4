// Exercise the public controller path to the three speed beams.
// Keep personal ghost and timing records out of the test.
import assert from 'node:assert/strict';
import { copyFileSync, constants, mkdirSync, mkdtempSync, rmSync } from 'node:fs';
import { join } from 'node:path';
import { tmpdir } from 'node:os';
import { call, cartPath, openCart, ROOT } from './lib/romdev.mjs';
import { checkWorld } from './lib/skybreak-frame.mjs';
import { readPng } from './lib/png.mjs';

const gpu = process.argv[2] || 'webgpu';
const want = k => process.argv.includes('--' + k);
const descent = want('cascade') ? 3 : want('tower') ? 2 : 1;
const camera = want('shoulder') ? 1 : want('chase') ? 2 : 0;
const tour = want('tour') || want('film');
const midday = tour || want('midday'),
  full = want('full'),
  film = want('film');
const tag = 'skybreak-speed-trap';
const dir = join(ROOT, 'out', tag);
mkdirSync(dir, { recursive: true });
if (tour) assert.equal(camera, 0);
const name = tour
  ? 'tour'
  : (midday ? 'day-' : 'late-') + ['helmet', 'shoulder', 'chase'][camera] + '-' + descent;
const source = cartPath('skybreak'),
  scratch = mkdtempSync(join(tmpdir(), tag + '-'));
process.env.GROUNDSWELL_CART_DIR = scratch;
let cart;
async function play(frames, pad = {}) {
  await call('input', { op: 'set', ports: [pad] }, cart.session);
  await cart.step(frames);
}
async function tap(b) {
  await play(3, { [b]: true });
  await play(3);
}
async function read() {
  return Object.fromEntries(
    Object.entries(await cart.state())
      .filter(([k]) => k.startsWith('game.'))
      .map(([k, v]) => [k.slice(5), v]),
  );
}
async function snap(label, expect = {}, capture = true) {
  const s = await read();
  console.log(
    label,
    s.drop,
    s.phase,
    s.tick,
    s.distance.toFixed(2),
    s.x.toFixed(2),
    s.beamHits,
    s.beams,
    s.exitSpeed,
    s.trapBest,
    s.direct,
    s.memoryPages,
  );
  for (const [k, v] of Object.entries(expect)) assert.equal(s[k], v, label + ' ' + k);
  if (capture) {
    const file = join(dir, name + '-' + label + '-' + gpu + '.png');
    await cart.shot(file);
    if (s.phase === 1 && !s.replay) {
      checkWorld(file);
      const { rgb } = readPng(file);
      let black = 0;
      for (let i = 0; i < rgb.length; i += 3) if (!(rgb[i] | rgb[i + 1] | rgb[i + 2])) ++black;
      assert.equal(black, 0, 'Unexposed pixels in ' + file);
    }
  }
  return s;
}
const tuck = { south: true, down: true };
async function launch(cold = false) {
  cart = await openCart('skybreak', { gpu, seed: null, tag });
  await play(16);
  if (!cold) await snap('title');
  await tap('down');
  await tap('down');
  if (!cold) await snap('menu');
  await tap('south');
  for (let i = 1; i < descent; ++i) await tap('west');
  const start = await snap(cold ? 'restored' : 'intro', {
    drop: descent,
    river: 0,
    mode: 5,
    route: 6,
    tick: 0,
    phase: 0,
    direct: 0,
  });
  assert.ok(start.memoryPages < 16384);
  if (cold) return start;
  if (!!start.sunset === midday) await tap('right');
  for (let n = (camera + 3 - start.camera) % 3; n > 0; --n) await tap('r');
  await snap('start', { drop: descent, trapBest: 0, sunset: +!midday, camera });
}
try {
  copyFileSync(source, join(scratch, 'skybreak.wasc'), constants.COPYFILE_FICLONE);
  await launch();
  const steps = [];
  let tick = 0,
    origin = 0;
  async function go(until, keys = tuck, label) {
    until += origin;
    const n = until - tick;
    tick = until;
    assert.ok(n > 0);
    if (film) steps.push({ frames: n, input: { ports: [keys] } });
    else {
      await play(n, keys);
      if (label) await snap(label);
    }
  }
  await play(1, { south: true });
  const timings = [
    [312, 578, 695],
    [204, 419, 575],
    [147, 300, 542],
  ];
  async function ride(id) {
    let i = 0;
    let right = id === 2;
    if (tour && id === 3) await go(4, { ...tuck, l: true });
    await go(39, tuck, 'ridge' + id);
    await go(id === 1 ? 111 : 90, tuck, 'takeoff' + id);
    if (id === 1) {
      await go(179, tuck, 'dive');
      await go(230, tuck, 'city');
    }
    for (const t of timings[id - 1]) {
      ++i;
      const f = '-' + id + i;
      if (tour && id === 3 && i === 3) {
        await go(t - 91, tuck);
        await go(t - 88, { ...tuck, l: true });
      }
      await go(t - 30, tuck, 'approach' + f);
      await go(t - 19, tuck, 'posts' + f);
      await go(t - 2, { ...tuck, [right ? 'right' : 'left']: true }, 'thread' + f);
      await go(t + 15, tuck, 'check' + f);
      right = !right;
      if (i < 3) await go(t + 58, tuck, 'drive' + f);
    }
    await go(timings[id - 1][2] + 79, {}, 'photo' + id);
  }
  await ride(descent);
  if (tour) {
    assert.equal(descent, 1);
    assert.ok(!full);
    for (let id = 2; id <= 3; id++) {
      if (!film) await snap('clear' + (id - 1), { phase: 2, drop: id - 1, beamHits: 3, newBest: 1 }, false);
      origin = tick;
      await go(19, {});
      await go(22, { west: true });
      await go(27, {});
      await go(30, { right: true, r: true });
      await go(95, {}, 'next' + id);
      await go(96, { south: true });
      origin = tick;
      await ride(id);
    }
  }
  if (film)
    await call(
      'frame',
      { op: 'video', steps, frames: tick, path: join(dir, name + '-' + gpu + '.mp4') },
      cart.session,
    );
  const result = await snap('result', {
    drop: tour ? 3 : descent,
    phase: 2,
    beams: 3,
    beamHits: 3,
    newBest: 1,
    river: 0,
    replay: 0,
  });
  assert.equal(result.exitSpeed, result.trapBest);
  assert.ok(result.exitSpeed > (!tour && descent === 1 ? 16000 : 14500));
  if (full) {
    await tap('south');
    await play(800, tuck);
    await snap('miss', {
      phase: 3,
      drop: descent,
      beamHits: descent === 1 ? 1 : 0,
      newBest: 0,
      trapBest: result.trapBest,
    });
    await tap('west');
    await snap('next', { phase: 0, drop: (descent % 3) + 1, trapBest: 0 });
    await tap('west');
    await tap('west');
    await snap('again', { phase: 0, drop: descent, trapBest: result.trapBest });
    await tap('north');
    await snap('direct', { phase: 0, direct: 1, trapBest: 0 }, false);
    await tap('east');
    await snap('routes', { phase: 0, drop: 0 }, false);
    await cart.close();
    cart = null;
    const saved = await launch(true);
    assert.equal(saved.trapBest, result.exitSpeed);
  }
} finally {
  if (cart) await cart.close();
  rmSync(scratch, { recursive: true, force: true });
}
