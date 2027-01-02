// Lower Crownline. Follow the centre line over both drops as a
// control, then attack the insides of the same bends using only a pad.
import assert from 'node:assert/strict';
import { constants, copyFileSync, mkdirSync, mkdtempSync, readFileSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { call, cartPath, openCart, ROOT } from './lib/romdev.mjs';
import { checkWorld } from './lib/skybreak-frame.mjs';
const gpu = process.argv[2] || 'webgpu';
const want = name => process.argv.includes('--' + name);
const camera = want('shoulder') ? 1 : want('chase') ? 2 : 0;
const tag = 'skybreak-open-ridge';
const dir = join(ROOT, 'out', tag);
mkdirSync(dir, { recursive: true });
const direct = want('direct');
const attacking = want('cut') || direct || want('film') || want('full');
const prefix = (direct ? 'direct-' : attacking ? 'cut-' : '') + (want('late') ? 'late-' : 'day-') + ['helmet', 'shoulder', 'chase'][camera];
const full = want('full'), film = want('film');
const source = cartPath('skybreak');
const scratch = full ? mkdtempSync(join(tmpdir(), tag + '-')) : null;
let cart;
const read = async () => Object.fromEntries(Object.entries(await cart.state())
  .filter(([k]) => k.startsWith('game.')).map(([k, v]) => [k.slice(5), v]));
const play = async (frames, pad = {}) => {
  await call('input', { op: 'set', ports: [pad] }, cart.session);
  await cart.step(frames);
};
const tap = async (key) => {
  await play(3, { [key]: true });
  await play(3);
};
async function mark(key, expect = {}) {
  const s = await read();
  const file = join(dir, [prefix, key, gpu].join('-') + '.png');
  await cart.shot(file);
  console.log(key, ...['phase', 'openRidge', 'tick', 'distance', 'x', 'velocity', 'riverGap',
    'riverPasses', 'camera', 'direct', 'riverTime', 'memoryPages'].map(k => +s[k]?.toFixed(2)));
  if (s.phase === 1) checkWorld(file);
  for (const [k, v] of Object.entries(expect)) assert.equal(s[k], v, key + ' ' + k);
  assert.ok(s.memoryPages < 16384);
  return s;
}
async function setup(cold = false) {
  cart = await openCart('skybreak', { gpu, seed: full ? null : 42, tag });
  await play(15);
  for (let i = 0; i < 3; ++i) await tap('down');
  if (!cold) await mark('menu');
  await tap('south');
  const start = await mark(cold ? 'restored' : 'intro', { mode: 5, route: 6, phase: 0, openRidge: 1,
    highWire: 0, afterRain: 0, river: 1, showdown: 0, distance: 902 });
  if (direct !== !!start.direct) await tap('north');
  if (!!start.sunset !== want('late')) await tap('right');
  for (let n = (camera + 3 - start.camera) % 3; n > 0; --n) await tap('r');
  return mark(cold ? 'saved' : 'grid', { camera, sunset: +want('late'), phase: 0, tick: 0, distance: 902, openRidge: 1, direct: +direct });
}
const pedal = { south: true }, tuck = { ...pedal, down: true };
// Climb the bank, reverse the steering, jump, then turn the front
// wheel uphill to catch the other side. Steering assist changes timing.
async function banks(best) {
  const [enter, lean, lip, turn, exit] = direct ? [225, 335, 353, 412, 462] : [135, 249, 263, 318, 389];
  const left = { ...tuck, left: true }, right = { ...tuck, right: true };
  await play(1, pedal);
  await play(enter, tuck);
  await play(lean - enter, right);
  await play(lip - lean, left);
  const bank = await mark('bank', { phase: 1, tick: lip, openRidge: 1 });
  assert.ok(bank.bankHeight > 1.8 && bank.x > 6);
  await play(3, { ...left, west: true });
  await play(turn - lip - 3, left);
  await mark('jump', { phase: 1, crossing: 1 });
  await play(exit - turn, right);
  const rail = await mark('catch', { phase: 1, crossing: 0, transfers: 1 });
  assert.ok(rail.transferWidth > 6 && rail.transferGain > 0);
  await play(280, left);
  const rim = await mark('rim', { phase: 4, openRidge: 1, riverBest: best });
  assert.ok(rim.fallMetres > 120 && rim.fallMetres < 260, 'distance from the race start');
  await play(3);
  await play(1, pedal);
  await play(26, tuck);
  await mark('restart', { phase: 1, openRidge: 1, tick: 26, transfers: 0, riverBest: best });
  await play(160, left);
  const fall = await mark('fall', { phase: 4, openRidge: 1, riverBest: best });
  assert.ok(fall.fallMetres > 14 && fall.fallMetres < 66, 'distance resets after a fall');
}
async function run() {
  await play(1, pedal);
  let tick = 0;
  for (const n of [42, 133, 244, 318, 512, 636, 824, 921, 1066, 1119, 1263, 1380, 1470, 1550, 1589]) {
    await play(n - tick, tuck);
    await mark(String(n), { phase: 1, tick: n, openRidge: 1 });
    tick = n;
  }
  await play(145, tuck);
  const result = await mark('home', { phase: 3, openRidge: 1 });
  assert.ok(result.riverGap < 0);
}
// Packed pad changes from tests/skybreak-rules.sh --open-ridge, with
// optional camera and instrument changes independent of the route.
async function cut() {
  const trace = readFileSync(join(ROOT, 'tests', 'skybreak-open-ridge.inputs'), 'utf8').trim()
    .split('\n').map(row => row.split(' ').map(Number)).filter(([d]) => d === +direct);
  const pad = {};
  const changes = new Map();
  function change(t, next) {
    changes.set(t, { ...changes.get(t), ...next });
  }
  for (const [, tick, axis, down] of trace)
    change(tick, { down: !!down, left: axis < 0, right: axis > 0 });
  const tour = want('tour') || want('film');
  if (tour) {
    for (const t of [291, 646, 1136]) {
      change(t, { r: true });
      change(t + 3, { r: false });
    }
    for (const t of [44, 1240]) {
      change(t, { l: true });
      change(t + 3, { l: false });
    }
  }
  const marks = [48, 119, 236, 314, 498, 579, 689, 806, 972, 1043, 1090, 1166, 1283, 1418, 1552, 1660];
  if (!want('film')) for (const t of marks) change(t, {});
  const steps = [];
  const run = async (frames, keys) => {
    if (want('film')) steps.push({ frames, input: { ports: [keys] } });
    else await play(frames, keys);
  };
  if (want('film')) await run(101, {});
  await run(1, pedal);
  let tick = 0;
  change(1710, {});
  for (const t of [...changes.keys()].sort((a,b) => a-b)) {
    if (t > tick) await run(t - tick, { ...pedal, ...pad });
    if (!want('film') && marks.includes(t))
      await mark(String(t), { phase: t < 1580 ? 1 : 2, openRidge: 1, direct: +direct });
    Object.assign(pad, changes.get(t));
    tick = t;
  }
  if (film) {
    // Let the result breathe, then inspect both front tyres at the stripe.
    await run(3, { r: true });
    await run(24, {});
    await run(37, { right: true });
    await run(42, {});
    const frames = steps.reduce((n, s) => n + s.frames, 0);
    await call('frame', { op: 'video', frames, steps, path: join(dir, 'open-ridge-' + gpu + '.mp4') },
      cart.session, { timeoutMs: 1200000 });
  }
  const result = await mark(film ? 'last' : 'home', { phase: 2, openRidge: 1, distance: 1168, trailPumps: 5 });
  assert.ok(result.riverGap > 0 && result.riverGap < 2.25);
  assert.ok(result.riverPasses > 0);
  assert.equal(result.riverBest, result.riverTime);
  if (!film) await tap('r');
  await mark('photo', { phase: 2, finishShot: 3, riverTime: result.riverTime });
  await tap('west');
  await mark('retry', { phase: 0, direct: +direct, openRidge: 1, riverBest: result.riverTime });
  if (full) {
    await cart.close();
    cart = null;
    const saved = await setup(true);
    assert.equal(saved.riverBest, result.riverTime);
    await tap('north');
    await mark('independent', { direct: +!direct, riverBest: 0, openRidge: 1 });
    await tap('north');
    await banks(result.riverTime);
  }
}
try {
  if (scratch) {
    copyFileSync(source, join(scratch, 'skybreak.wasc'), constants.COPYFILE_FICLONE);
    process.env.GROUNDSWELL_CART_DIR = scratch;
  }
  await setup();
  if (attacking) await cut();
  else await run();
} finally {
  if (cart) await cart.close();
  if (scratch) rmSync(scratch, { recursive: true, force: true });
}
