// Drive all four lanes through the live controls and compare results
// after restarting the cartridge. Never write into a player's save.
import assert from 'node:assert/strict';
import { constants, copyFileSync, mkdirSync, mkdtempSync, readFileSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { call, cartPath, openCart, ROOT } from './lib/romdev.mjs';
import { checkWorld } from './lib/skybreak-frame.mjs';
const gpu = process.argv[2] || 'webgpu';
const want = name => process.argv.includes('--' + name);
const camera = want('shoulder') ? 1 : want('chase') ? 2 : 0;
const dq = want('dq'), joker = dq || want('joker');
const hands = want('hands');
const tag = hands ? 'skybreak-no-hander' : joker ? 'skybreak-joker' : 'skybreak-four-cross';
const dir = join(ROOT, 'out', tag);
mkdirSync(dir, { recursive: true });
const direct = want('direct');
const film = want('film'), full = want('full'), upper = !want('lower');
const fall = want('fall'), lateBrake = want('lose');
const branch = !joker || dq ? 0 : upper ? (direct ? 1 : 2) : (direct ? 3 : 4);
assert.ok(!dq || (full && !fall && !film));
assert.ok(!joker || !lateBrake);
assert.ok(!hands || (!joker && !lateBrake && !fall));
assert.ok(!fall || (!film && !lateBrake));
assert.ok(!lateBrake || (full && (upper || direct) && !film));
const prefix = [upper ? 'summit' : 'lower', direct ? 'direct' : 'assisted', want('late') ? 'late' : 'day', ['helmet', 'shoulder', 'chase'][camera]].join('-') +
  (dq ? '-dq' : fall ? '-fall' : lateBrake ? '-brake' : '') + (want('clouds') ? '-clouds' : '');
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
    'crossPlace', 'crossPasses', 'crossWheel', 'camera', 'direct', 'riverTime', 'tapStage', 'brakeTaps', 'crossRed', 'crossTeal', 'crossAmber', 'memoryPages'].map(k => +s[k]?.toFixed(2)));
  if (joker) {
    console.log('J', s.joker, s.jokerNext, s.jokerEntry, s.jokerDone, s.jokerRed, s.jokerTeal, s.jokerAmber);
    if (!['menu', 'normal'].includes(key)) assert.equal(s.joker, 1);
  }
  if (hands) console.log('hands', s.handStage, s.handTime, s.reach, s.noHanders, s.handBest, s.trailPumps);
  if (s.phase === 1) checkWorld(file);
  for (const [k, v] of Object.entries(expect)) assert.equal(s[k], v, key + ' ' + k);
  assert.ok(s.memoryPages < 16384);
  return s;
}
async function grid(cold = false) {
  cart = await openCart('skybreak', { gpu, seed: full ? null : 42, tag });
  await play(15);
  for (let i = 0; i < 4; ++i) await tap('down');
  if (!cold) await mark('menu');
  await tap('south');
  const init = await read();
  assert.equal(init.fourCross, 1);
  if (joker) {
    assert.equal(init.joker, 0);
    await tap('select');
    assert.equal((await read()).joker, 1);
  }
  if (!upper) await tap('down');
  if (direct !== !!init.direct) await tap('north');
  if (want('late') !== !!init.sunset) await tap('right');
  if (want('clouds')) {
    // Changing the inversion must leave the light, line and steering
    // alone. Check the return to clear weather on both hills as well.
    assert.equal(init.cloudSea, 0);
    for (const layer of full && !cold ? [1, 0, 1] : [1]) {
      await tap('left');
      const weather = await read();
      assert.equal(weather.cloudSea, layer);
      assert.equal(weather.sunset, +want('late'));
      assert.equal(weather.direct, +direct);
      assert.equal(weather.openRidge, upper ? 2 : 1);
      assert.equal(weather.tick, 0);
      assert.equal(weather.joker, +joker);
    }
  }
  for (let n = (camera + 3 - init.camera) % 3; n > 0; --n) await tap('r');
  return mark(cold ? 'saved' : 'grid', { phase: 0, mode: 5, river: 1, showdown: 0,
    openRidge: upper ? 2 : 1, fourCross: 1, crossPlace: 4, crossPasses: 0,
    direct: +direct, sunset: +want('late'), camera, tick: 0 });
}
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
async function race() {
  const events = new Map();
  const change = (t, p = {}) => events.set(t, { ...events.get(t), ...p });
  const returns = [];
  let away = false;
  const trace = readFileSync(join(ROOT, 'tests', tag + '.inputs'), 'utf8').trim()
    .split('\n').map(row => row.split(' ').map(Number));
  for (const [hill, control, ...row] of trace) {
    if (hill !== +upper || control !== +direct || (joker && row.shift() !== branch)) continue;
    const [t, axis, down, grab] = row;
    if (hands && away && !grab) returns.push(t);
    away = !!grab;
    change(t, { left: axis < 0, right: axis > 0, down: !!down, [hands ? 'select' : 'north']: !!grab });
  }
  assert.ok(events.has(0));
  const marks = upper ? [35, 110, 228, 337, 396, 446, 503, 609, 715, 902, 1061, 1188, 1247] :
    [30, 102, 204, 369, 473, 575, 624, 744, 851, 1017, 1156, 1268, 1402, 1500, 1549];
  const pair = [0, 277, 789, 1193, 1523][branch], clear = [0, 306, 829, 1245, 1540][branch];
  if (branch) marks.push(pair, clear);
  if (hands) {
    assert.equal(returns.length, upper ? 2 : 3);
    for (const t of returns) marks.push(t - 23, t, t + 5, t + 14, t + 31);
  }
  if (!film && !fall && !lateBrake) for (const t of marks) change(t);
  // Brake too early on the last approach or steer off the cliff.
  // Remove every later correction from the winning line.
  if (fall || lateBrake) {
    const t = fall ? (upper ? 1020 : 1270) : (upper ? 1150 : 1525);
    for (const at of events.keys()) if (at >= t) events.delete(at);
    change(t, { left: fall, right: false, down: false, north: lateBrake });
    if (lateBrake) change(t + 31, { north: false });
  }
  if (want('tour'))
    for (const t of [272, 633, 953]) {
      change(t, { r: true });
      change(t + 2, { r: false });
    }
  const pad = { south: true }, steps = [];
  const run = (frames, input) => steps.push({ frames, input: { ports: [input] } });
  if (film) run(98, {});
  run(1, { south: true });
  change(fall ? (upper ? 1300 : 1520) : upper ? 1320 : 1630);
  let tick = 0;
  for (const t of [...events.keys()].sort((a, b) => a - b)) {
    if (t > tick) run(t - tick, { ...pad });
    if (!film && !fall && !lateBrake && marks.includes(t)) {
      await drive(steps);
      const s = await mark(t, { phase: 1, tick: t, fourCross: 1 });
      assert.ok(s.crossPlace > 0 && s.crossPlace <= 4);
      for (const release of returns) {
        if (t === release - 23 || t === release) {
          assert.equal(s.handStage, 1);
          assert.equal(s.reach, 1);
          assert.ok(s.handTime >= 6);
        } else if (t === release + 5) {
          assert.equal(s.handStage, 4);
          assert.ok(s.reach > .62 && s.reach < .67);
        } else if (t === release + 14) {
          assert.equal(s.handStage, 4);
          assert.equal(s.reach, 0);
        } else if (t === release + 31) {
          assert.equal(s.handStage, 5);
          assert.equal(s.noHanders, returns.indexOf(release) + 1);
        }
      }
      if (joker) {
        assert.equal(s.jokerDone, branch && t >= clear ? branch : 0);
        if (t === pair) assert.equal(s.jokerEntry, branch);
      }
    }
    Object.assign(pad, events.get(t));
    tick = t;
  }
  if (!film) await drive(steps);
  else {
    run(86, {});
    // Keep the entire finish on screen. The lower course is won by
    // five centimetres in Direct. Use Camera to inspect the two chips.
    if (!joker && !hands && !upper && direct) {
      run(3, { r: true });
      run(126, {});
    }
    const frames = steps.reduce((n, x) => n + x.frames, 0);
    await call('frame', { op: 'video', frames, steps, path: join(dir, prefix + '-' + gpu + '.mp4') },
      cart.session, { timeoutMs: 720000 });
  }
  if (fall) {
    const lost = await mark('off', { phase: 4, fourCross: 1, practice: 0 });
    assert.ok(lost.checkpoint > 0 && lost.checkpoint < lost.tick);
    await tap('west');
    const reset = await mark('checkpoint', { phase: 1, fourCross: 1, waiting: 1,
      tick: lost.checkpoint, practice: 1, riverBest: lost.riverBest });
    await play(25, { south: true });
    const live = await mark('practice', { phase: 1, fourCross: 1, waiting: 0, practice: 1 });
    assert.ok(live.distance > reset.distance && live.crossPasses >= reset.crossPasses);
    for (const key of ['crossRed', 'crossTeal', 'crossAmber']) assert.notEqual(live[key], reset[key]);
    return;
  }
  if (dq) {
    const lost = await mark('rank', { phase: 3, fourCross: 1, riverBest: 0, jokerDone: 0,
      jokerNext: upper ? 3 : 4, jokerEntry: 0, crossPlace: 4 });
    if (upper) assert.ok(lost.riverGap > 0, 'First across the line still loses without a Joker');
    await tap('r');
    await mark('review', { phase: 3, finishShot: 1 });
    await tap('west');
    await mark('again', { phase: 0, fourCross: 1, tick: 0, riverBest: 0, jokerDone: 0, jokerNext: 0 });
    return;
  }
  if (lateBrake) {
    const lost = await mark('rank', { phase: 3, fourCross: 1, crossPlace: direct ? 2 : 3,
      tick: upper ? (direct ? 1278 : 1301) : 1579, riverBest: 0 });
    assert.ok(lost.riverGap < 0 && lost.riverTime > 0);
    await tap('r');
    await mark('photo', { phase: 3, finishShot: Math.abs(lost.riverGap) <= 2.25 ? 3 : 1 });
    await tap('west');
    await mark('again', { phase: 0, fourCross: 1, tick: 0, riverBest: 0, crossPasses: 0 });
    await tap('south');
    await mark('restart', { phase: 1, fourCross: 1, crossPlace: 4, practice: 0 });
    return;
  }
  const result = await mark('finish', { phase: 2, fourCross: 1, crossPlace: 1,
    tick: hands ? (upper ? (direct ? 1249 : 1270) : 1571) :
      joker ? [0, 1295, 1292, 1593, 1587][branch] : upper ? (direct ? 1264 : 1270) : (direct ? 1577 : 1573) });
  if (joker) {
    assert.equal(result.jokerDone, branch);
    for (const key of ['jokerRed', 'jokerTeal', 'jokerAmber']) assert.ok(result[key] > 0);
  }
  if (hands) {
    assert.equal(result.brakeTaps, 0);
    assert.equal(result.trailPumps, upper ? (direct ? 2 : 3) : 4);
    assert.equal(result.noHanders, returns.length);
    assert.equal(result.handBest, upper ? (direct ? 163 : 155) : (direct ? 105 : 102));
    assert.equal(result.reach, 0);
  }
  assert.ok(result.riverGap > 0 && result.crossPasses >= 3);
  assert.equal(result.riverBest, result.riverTime);
  if (hands || joker || !film || upper || !direct) await tap('r');
  await mark('photo', { phase: 2, finishShot: result.riverGap <= 2.25 ? 3 : 1 });
  await tap('west');
  await mark('retry', { phase: 0, crossPlace: 4, riverBest: result.riverTime, fourCross: 1 });
  if (hands) {
    const reset = await read();
    for (const key of ['handStage', 'handTime', 'handBest', 'reach', 'noHanders']) assert.equal(reset[key], 0);
  }
  if (full) {
    await cart.close();
    cart = null;
    assert.equal((await grid(true)).riverBest, result.riverTime);
    if (joker) {
      await tap('select');
      await mark('normal', { joker: 0, fourCross: 1, riverBest: 0 });
      await tap('select');
      await mark('back', { joker: 1, fourCross: 1, riverBest: result.riverTime, jokerNext: 0, jokerDone: 0 });
    }
    await tap('up');
    await mark('alternate', { fourCross: 1, openRidge: upper ? 1 : 2, riverBest: 0 });
    await tap('up');
    await tap('north');
    await mark('other', { fourCross: 1, direct: +!direct, riverBest: 0 });
  }
}
try {
  if (full) {
    copyFileSync(source, join(scratch, 'skybreak.wasc'), constants.COPYFILE_FICLONE);
    process.env.GROUNDSWELL_CART_DIR = scratch;
  }
  await grid();
  await race();
} finally {
  if (cart) await cart.close();
  if (scratch) rmSync(scratch, { recursive: true, force: true });
}
