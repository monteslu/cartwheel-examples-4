// Ride all three rounds from the title using normal controller inputs.
// Keep this save and all captured media outside the player's files.
import assert from 'node:assert/strict';
import { copyFileSync, constants, mkdirSync, mkdtempSync, rmSync } from 'node:fs';
import { join } from 'node:path';
import { tmpdir } from 'node:os';
import { call, cartPath, openCart, ROOT } from './lib/romdev.mjs';
import { checkWorld } from './lib/skybreak-frame.mjs';
import { readPng } from './lib/png.mjs';

const gpu = process.argv[2] || 'webgpu';
const want = (k) => process.argv.includes('--' + k);
const film = want('film'),
  full = want('full');
const silver = want('silver'),
  loss = want('loss'),
  gold = want('gold');
const tag = 'skybreak-showdown',
  name = silver ? 'silver' : loss ? 'loss' : gold ? 'gold' : 'tour';
const dir = join(ROOT, 'out', tag);
mkdirSync(dir, { recursive: true });
const source = cartPath('skybreak'),
  scratch = mkdtempSync(join(tmpdir(), tag + '-'));
process.env.GROUNDSWELL_CART_DIR = scratch;
let cart,
  rolling = false;
const steps = [];
async function play(frames, pad = {}) {
  if (rolling) {
    steps.push({ frames, input: { ports: [pad] } });
    return;
  }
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
  if (rolling) return;
  const s = await read();
  console.log(
    label,
    s.phase,
    s.showdown,
    s.showdownWins,
    s.showdownTotal,
    s.showdownAward,
    s.raceShell,
    s.direct,
    s.tick,
    s.riverTime,
    s.riverPasses,
    s.riverGap.toFixed(3),
    s.trailPumps,
    s.camera,
    s.replay,
    s.memoryPages,
  );
  assert.ok(s.memoryPages > 0 && s.memoryPages < 16384);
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
const pedal = { south: true };
async function launch(cold = false) {
  cart = await openCart('skybreak', { gpu, seed: null, tag });
  await play(16);
  await tap('down');
  await tap('south');
  const s = await snap(cold ? 'cold' : 'single', {
    river: 1,
    phase: 0,
    highWire: 0,
    afterRain: 0,
    showdown: 0,
  });
  if (cold) return s;
  if (s.sunset) await tap('right');
  for (let n = (3 - s.camera) % 3; n > 0; n--) await tap('r');
  await tap('l');
  await snap('grid', { showdown: 1, showdownWins: 0, showdownTotal: 0, raceShell: 0, camera: 0 });
}
async function next(label, round, wins) {
  await play(25);
  await tap('south');
  await play(41);
  await snap(label, {
    phase: 0,
    showdown: round,
    showdownWins: wins,
    afterRain: +(round === 3),
    highWire: +(round === 2),
    practice: 0,
  });
}
async function start() {
  await play(1, pedal);
  let tick = 0;
  return async (end, keys = tuck, label) => {
    assert.ok(end > tick);
    await play(end - tick, keys);
    tick = end;
    if (label) await snap(label);
  };
}
try {
  copyFileSync(source, join(scratch, 'skybreak.wasc'), constants.COPYFILE_FICLONE);
  await launch();
  if (full) {
    await tap('up');
    await tap('north');
    await snap('opener', { showdown: 1, direct: 1, afterRain: 1 });
    await tap('l');
    await snap('exit', { showdown: 0, direct: 1, afterRain: 1 }, false);
    await tap('north');
    await tap('west');
    await tap('l');
    await snap('return', { showdown: 1, direct: 0, afterRain: 0, highWire: 0 }, false);
  }
  rolling = film;
  const grid = !film && want('idle') ? await snap('hold', { phase: 0, tick: 0 }) : null;
  await play(70);
  if (grid) {
    const held = await snap('breath', {
      gridTicks: grid.gridTicks + 70,
      tick: 0,
      phase: 0,
      showdown: 1,
      showdownTotal: 0,
      riverTime: 0,
    });
    assert.equal(held.riverGap, grid.riverGap);
    const frame = label => readPng(join(dir, name + '-' + label + '-' + gpu + '.png')).rgb;
    const a = frame('hold'), b = frame('breath');
    let motion = 0;
    for (let i = 0; i < a.length; i += 3) if (Math.abs(a[i+1] - b[i+1]) > 8) ++motion;
    assert.ok(motion > 40000, 'The view from the starting grid is frozen');
  }
  let go = await start();
  await go(245, tuck, 'draft');
  await go(379);
  await go(406, loss || gold ? tuck : { ...tuck, right: true });
  await go(521, tuck, 'plunge');
  await go(524, { ...tuck, r: true });
  await go(816, tuck, 'ridge');
  await go(819, { ...tuck, r: true });
  await go(972, tuck, 'bend');
  await go(994, gold ? { ...tuck, right: true } : tuck);
  await go(1064, tuck, 'stream');
  await go(1133);
  await go(1200, {});
  const first = await snap('first', {
    showdown: 1,
    phase: loss ? 3 : 2,
    showdownWins: +!loss,
    showdownTotal: loss ? 0 : gold ? 18820 : 18224,
    showdownAward: 0,
  });
  if (!want('short')) {
    await next('wire', 2, +!loss);
    if (full) {
      await tap('up');
      await tap('west');
      await tap('north');
      await snap('locked', { showdown: 2, direct: 0, highWire: 1, showdownWins: +!loss }, false);
      await play(185, { ...tuck, left: true });
      await play(79);
      await snap('fall', { phase: 4, showdown: 2, showdownWins: +!loss, showdownTotal: first.showdownTotal });
    }
    const jump = silver || loss ? tuck : pedal;
    go = await start();
    await go(65, tuck, 'shadow');
    await go(208);
    await go(283, jump, 'load');
    await go(363);
    await go(366, { ...tuck, r: true });
    await go(496, tuck, 'ledge');
    await go(573, jump);
    await go(676);
    await go(679, { ...tuck, r: true });
    await go(806, tuck, 'shelf');
    await go(858, jump);
    await go(944, tuck, 'edge');
    await go(947, { ...tuck, r: true });
    await go(1192);
    await go(1287, jump, 'last');
    await go(1404);
    await go(1472, {});
    const wins = loss ? 0 : silver ? 1 : 2;
    await snap('second', { phase: jump === tuck ? 3 : 2, showdown: 2, showdownWins: wins, showdownAward: 0 });
    await next('rain', 3, wins);
    await tap('left');
    await tap('r');
    await play(41);
    go = await start();
    await go(97, tuck, 'spray');
    await go(395, tuck, 'chase');
    await go(410, { ...tuck, left: true });
    await go(473, tuck, 'accelerate');
    await go(476, { ...tuck, r: true });
    await go(517, tuck, 'pass');
    await go(870, tuck, 'race');
    await go(873, { ...tuck, r: true });
    await go(1049, tuck, 'pressure');
    await go(1441, tuck, 'sprint');
    await go(1499);
    await go(1588, {});
    const prize = loss ? 0 : silver ? 1 : gold ? 2 : 3;
    const result = {
      phase: 2,
      showdown: 3,
      showdownWins: wins + 1,
      showdownAward: prize,
      showdownUpgrade: +!!prize,
      raceShell: 0,
      riverTime: 24895,
    };
    await snap('result', result);
    await tap('r');
    await play(53, { right: true });
    await play(36, { up: true });
    await snap('photo', { ...result, finishShot: 3 });
    await play(60, { left: true });
    await play(18);
    await tap('r');
    await play(43);
    await snap('card', { ...result, finishShot: 1 });
    if (film) {
      rolling = false;
      const frames = steps.reduce((n, s) => n + s.frames, 0);
      console.log('Recording', frames, 'frames');
      await call(
        'frame',
        { op: 'video', steps, frames, path: join(dir, name + '-' + gpu + '.mp4') },
        cart.session,
        { timeoutMs: 1200000 },
      );
    }
    const finish = await snap('podium', { ...result, finishShot: 1 });
    assert.equal(finish.jerseys >>> 28, prize);
    if (full) {
      await play(23, { l: true });
      await play(40);
      await snap('review', { replay: 1, showdown: 3, showdownWins: wins + 1 });
      await tap('south');
      await snap('restored', { ...result, replay: 0, jerseys: finish.jerseys }, false);
    }
    await next('rematch', 1, 0);
    await snap('fitted', { showdownTotal: 0, showdownAward: 0, raceShell: prize }, false);
    await tap('r');
    await snap('bars', { camera: 0, raceShell: prize });
    go = await start();
    await go(42, tuck, 'rings');
    await go(45, { ...tuck, r: true });
    await go(97, tuck, 'helmet');
    await go(228, tuck, 'paint');
    await tap('east');
    await snap('routes', { showdown: 0, raceShell: 0, river: 0, phase: 0 }, false);
    if (full) {
      await cart.close();
      cart = null;
      const check = await launch(true);
      assert.equal(check.raceShell, prize);
      assert.equal(check.jerseys, finish.jerseys);
      await tap('north');
      await snap('direct', { showdown: 0, raceShell: 0, direct: 1, riverBest: 0 }, false);
      await tap('north');
      await snap('assist', { showdown: 0, direct: 0, raceShell: prize, riverBest: first.riverBest }, false);
    }
  }
} finally {
  if (cart) await cart.close();
  rmSync(scratch, { recursive: true, force: true });
}
