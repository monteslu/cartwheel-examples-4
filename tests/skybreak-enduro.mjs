// The full Crownline race, from the summit grid to the valley.
// Reuse the native control trace, including mid-air brake taps.
import assert from 'node:assert/strict';
import { constants, copyFileSync, mkdirSync, mkdtempSync, readFileSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { call, cartPath, openCart, ROOT } from './lib/romdev.mjs';
import { checkWorld } from './lib/skybreak-frame.mjs';
const gpu = process.argv[2] || 'webgpu';
const want = name => process.argv.includes('--' + name);
const camera = want('shoulder') ? 1 : want('chase') ? 2 : 0;
const tag = 'skybreak-enduro';
const dir = join(ROOT, 'out', tag);
mkdirSync(dir, { recursive: true });
const direct = want('direct');
const film = want('film'), full = want('full'), split = film && want('first-split');
const prefix = [direct ? 'direct' : 'assisted', want('late') ? 'late' : 'day', ['helmet', 'shoulder', 'chase'][camera]].join('-') +
  (want('clouds') ? '-clouds' : '');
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
    'riverPasses', 'enduroSector', 'camera', 'direct', 'riverTime', 'tapStage', 'brakeTaps', 'tipAngle', 'rearLock', 'memoryPages'].map(k => +s[k]?.toFixed(2)));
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
  assert.equal((await read()).openRidge, 1);
  if (want('quick')) await mark('choices', { openRidge: 1 });
  await tap('select');
  const grid = { mode: 5, route: 6, phase: 0, openRidge: 3, highWire: 0, afterRain: 0,
    river: 1, pursuit: 0, showdown: 0, distance: 0, enduroSector: 0 };
  if (!cold && want('quick')) {
    await mark('entry', grid);
    await tap('l');
    assert.equal((await read()).pursuit, 1);
    await tap('l');
    assert.equal((await read()).openRidge, 3);
    await tap('select');
    assert.equal((await read()).openRidge, 1);
    await tap('up');
    assert.equal((await read()).openRidge, 2);
    await tap('select');
    assert.equal((await read()).openRidge, 3);
  }
  const start = await read();
  if (direct !== !!start.direct) await tap('north');
  if (!!start.sunset !== want('late')) await tap('right');
  if (want('clouds')) {
    // Changing the inversion must leave the light, line and steering
    // alone. Return to clear weather before the final selection.
    assert.equal(start.cloudSea, 0);
    for (const layer of full && !cold ? [1, 0, 1] : [1]) {
      await tap('left');
      const weather = await read();
      assert.equal(weather.cloudSea, layer);
      assert.equal(weather.sunset, +want('late'));
      assert.equal(weather.direct, +direct);
      assert.equal(weather.openRidge, 3);
      assert.equal(weather.tick, 0);
    }
  }
  for (let n = (camera + 3 - start.camera) % 3; n > 0; --n) await tap('r');
  return mark(cold ? 'saved' : 'grid', { ...grid, camera, sunset: +want('late'), tick: 0, direct: +direct });
}
async function bank() {
  await play(1, { south: true });
  await play(88, { south: true, right: true, down: true });
  const bank = await mark('bank', { phase: 1, openRidge: 3, tick: 88, enduroSector: 0 });
  assert.ok(bank.x > 5.6 && bank.bankHeight > 1.78);
  await play(430, { south: true, left: true, down: true });
  await mark('fall', { phase: 4, openRidge: 3, enduroSector: 0 });
  await play(3);
  await play(1, { south: true });
  await play(113, { south: true, down: true });
  await mark('restart', { phase: 1, tick: 113, openRidge: 3, enduroSector: 0, enduroFirst: 0 });
}
// One input timeline per camera stop, even if the rider changes
// direction or pulls the brake several times between screenshots.
async function drive(steps) {
  if (!steps.length) return;
  let until = cart.frame;
  const entries = steps.splice(0).map(({ frames, input }) => {
    const frame = until;
    until += frames;
    const pad = input.ports[0];
    return { frame, until, buttons: Object.keys(pad).filter(key => pad[key]) };
  });
  await cart.timeline(entries, until);
}
// Ride through the first timing line again with a saved best. Crash
// below the next safe checkpoint and resume there without resetting
// the timing line or making the practice run eligible for a record.
async function resume(trace, best) {
  const steps = [{ frames: 1, input: { ports: [{ south: true }] } }];
  const pad = { south: true };
  let tick = 0;
  for (const [, t, axis, down, brake] of [...trace.filter(([, t]) => t < 3210),
         [0, 2910], [0, 3210]].sort((a, b) => a[1] - b[1])) {
    if (t > tick) steps.push({ frames: t - tick, input: { ports: [{ ...pad }] } });
    if (axis !== undefined)
      Object.assign(pad, { left: axis < 0, right: axis > 0, north: !!brake, down: !!down });
    else {
      await drive(steps);
      if (t === 2910)
        await mark('versus', { openRidge: 3, enduroSector: 1, riverBest: best, phase: 1 });
    }
    tick = t;
  }
  const before = await read();
  assert.ok(before.checkpoint > before.enduroFirst);
  await play(305, { south: true, left: true });
  const fall = await mark('cliff', { phase: 4, openRidge: 3, riverBest: best, enduroSector: 1 });
  await tap('west');
  await mark('checkpoint', { phase: 1, openRidge: 3, practice: 1, waiting: 1, tick: fall.checkpoint,
    enduroSector: 1, enduroFirst: before.enduroFirst, riverBest: best });
  await play(22, { south: true });
  await mark('practice', { phase: 1, practice: 1, waiting: 0, enduroSector: 1,
    enduroFirst: before.enduroFirst, riverBest: best });
}
async function downhill() {
  const trace = readFileSync(join(ROOT, 'tests', 'skybreak-enduro.inputs'), 'utf8').trim()
    .split('\n').map(s => s.split(' ').map(Number)).filter(([d]) => d === +direct);
  const steps = [], pad = { south: true }, changes = new Map();
  function change(t, keys = {}) {
    changes.set(t, { ...changes.get(t), ...keys });
  }
  for (const [, t, axis, down, brake] of trace)
    change(t, { left: axis < 0, right: axis > 0, down: !!down, north: !!brake });
  if (film || want('tour')) {
    for (const t of [778, 1360, 2055, 3060, 3540, 3910, 4836, 5225, 5540, 6726, 7377, 7820, 8550, 8950, 9274]) {
      change(t, { r: true });
      change(t + 3, { r: false });
    }
    for (const t of [65, 350, 1050, 2250, 3040, 3900, 4775, 5515, 6075, 7640, 8501, 9322]) {
      change(t, { l: true });
      change(t + 3, { l: false });
    }
  }
  const marks = [108, 337, 444, 908, 1132, 1805, 2210, 2452, 2665, 2809, 2846, 2921, 3447,
    3956, 4120, 4359, 4670, 4967, 5332, 5667, 5779, 6116, 6604, 6950, 7278, 7653,
    8100, 8267, 8379, 8821, 9122, 9578, 9733];
  if (!film) for (const t of marks) change(t);
  const run = (frames, keys) => steps.push({ frames, input: { ports: [keys] } });
  if (film) run(120, {});
  run(1, { south: true });
  const last = split ? 3024 : 10040;
  change(last);
  let tick = 0;
  for (const t of [...changes.keys()].sort((a, b) => a - b)) {
    if (t > last) break;
    if (t > tick) run(t - tick, { ...pad });
    if (!film && marks.includes(t)) {
      await drive(steps);
      const s = await mark(String(t), { phase: 1, openRidge: 3, direct: +direct, tick: t });
      const sector = +(s.distance >= 381) + +(s.distance >= 721) + +(s.distance >= 1168);
      assert.equal(s.enduroSector, sector);
      // Compare the crest, the landing and the first exposed bank
      // across lighting modes without recording an entire race.
      if (want('summit') && t === 1132) return;
      if (sector && t > 3000) assert.ok(s.enduroFirst > 0 && s.enduroRed > 0);
    }
    Object.assign(pad, changes.get(t));
    tick = t;
  }
  if (!film) await drive(steps);
  if (film) {
    if (!split) {
      run(3, { r: true });
      run(24, {});
      run(60, { right: true });
      run(55, {});
    }
    const frames = steps.reduce((n, s) => n + s.frames, 0);
    await call('frame', { op: 'video', frames, steps, path: join(dir, (split ? 'split-' : 'enduro-') + gpu + '.mp4') },
      cart.session, { timeoutMs: 1530000 });
    if (split) {
      const s = await mark('split', { phase: 1, openRidge: 3, enduroSector: 1, tick: last });
      assert.ok(s.enduroFirst > 0 && s.enduroRed > 0);
      return;
    }
  }
  const result = await mark('home', { phase: 2, openRidge: 3, enduroSector: 3, distance: 1440 });
  assert.ok(result.riverGap > 0 && result.riverTime > 150000 && result.riverTime < 177000);
  assert.ok(result.riverPasses >= 5 && result.brakeTaps >= 3 && result.trailPumps >= 7);
  assert.equal(result.riverBest, result.riverTime);
  if (!film) await tap('r');
  const close = result.riverGap <= 2.25;
  await mark(close ? 'photo' : 'angle', { phase: 2, finishShot: close ? 3 : 1, riverTime: result.riverTime });
  await tap('west');
  await mark('retry', { phase: 0, direct: +direct, openRidge: 3, riverBest: result.riverTime,
    brakeTaps: 0, enduroFirst: 0, enduroSector: 0 });
  if (full) {
    await cart.close();
    cart = null;
    const saved = await setup(true);
    assert.equal(saved.riverBest, result.riverTime);
    await tap('north');
    await mark('independent', { direct: +!direct, riverBest: 0, openRidge: 3 });
    await tap('north');
    if (want('resume')) return resume(trace, result.riverTime);
    await tap('up');
    await mark('short', { direct: +direct, openRidge: 1, riverBest: 0 });
  }
}
try {
  if (full) {
    copyFileSync(source, join(scratch, 'skybreak.wasc'), constants.COPYFILE_FICLONE);
    process.env.GROUNDSWELL_CART_DIR = scratch;
  }
  await setup();
  if (want('quick')) await bank();
  else await downhill();
} finally {
  if (cart) await cart.close();
  if (scratch) rmSync(scratch, { recursive: true, force: true });
}
