// Ride the meltwater ford from each camera on Crownline.
import assert from 'node:assert/strict';
import { copyFileSync, constants, readFileSync, mkdirSync, mkdtempSync, rmSync } from 'node:fs';
import { join } from 'node:path';
import { tmpdir } from 'node:os';
import { call, cartPath, openCart, ROOT } from './lib/romdev.mjs';
import { checkWorld } from './lib/skybreak-frame.mjs';
import { readPng } from './lib/png.mjs';

const gpu = process.argv[2] || 'webgpu';
const want = k => process.argv.includes('--' + k);
const tour = want('tour'),
  film = want('video'),
  hidden = tour || want('clean'),
  camera = want('chase') ? 2 : want('shoulder') ? 1 : 0;
const dir = join(ROOT, 'out/skybreak-ford');
mkdirSync(dir, { recursive: true });
const source = cartPath('skybreak'),
  scratch = mkdtempSync(join(tmpdir(), 'skybreak-ford-'));
const path = join(scratch, 'skybreak.wasc');
process.env.GROUNDSWELL_CART_DIR = scratch;
const skim = tour || want('skim'),
  direct = want('direct'),
  midday = tour || want('midday');
if (tour) assert.ok(!direct && !camera);
const name = tour
  ? 'tour'
  : (midday ? 'day-' : '') +
    (direct ? 'direct-' : '') +
    (skim ? 'skim-' : '') +
    (hidden ? 'clean' : 'hud') +
    '-' +
    ['helmet', 'shoulder', 'chase'][camera];
const pedal = { south: true };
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
async function shoot(label, world = true) {
  const file = join(dir, name + '-' + label + '-' + gpu + '.png');
  await cart.shot(file);
  if (world) {
    checkWorld(file);
    if (midday && skim && [916, 1079, 'orbit', 'lens1', 'crux', 'lift'].includes(label)) checkExposure(file);
  }
  return file;
}
// The film response has a positive black level. A non-finite highlight
// or a negative interpolated pigment can survive a rewind check when
// both images resolve the same sample to pure black.
function checkExposure(file) {
  const { rgb } = readPng(file);
  let holes = 0;
  for (let i = 0; i < rgb.length; i += 3) if (!(rgb[i] | rgb[i + 1] | rgb[i + 2])) ++holes;
  assert.equal(holes, 0, 'Unexposed pixels in ' + file);
}
async function launch(fn) {
  cart = await openCart('skybreak', { gpu, seed: null, tag: 'skybreak-ford' });
  try {
    await play(16);
    for (const b of ['south', 'left', 'up', 'up']) await tap(b);
    const menu = await read();
    assert.equal(menu.mode, 5);
    assert.equal(menu.route, 6);
    assert.equal(menu.direct, 0);
    assert.ok(menu.memoryPages > 0 && menu.memoryPages < 16384);
    console.log('Memory pages', menu.memoryPages);
    await fn(menu);
  } finally {
    await cart.close();
  }
}
try {
  copyFileSync(source, path, constants.COPYFILE_FICLONE);
  await launch(async menu => {
    for (let i = 0; i < (camera + 3 - menu.camera) % 3; i++) await tap('r');
    if (!!menu.hidden !== hidden) await tap('l');
    if (direct) await tap('north');
    assert.equal((await read()).direct, +direct);
    if (midday) {
      await tap('west');
      assert.equal((await read()).guide, 1);
      if (!film) await shoot('guide', false);
      await tap('right');
      assert.equal((await read()).sunset, 0);
    }
    assert.equal(menu.bestSkim, 0);
    const start = tour ? 360 : 810,
      offset = direct ? 38 : 0;
    let now = start;
    const steps = [];
    await play(start + 1, pedal);
    async function roll(n, pad = {}) {
      assert.ok(n > 0);
      if (film) steps.push({ frames: n, input: { ports: [pad] } });
      else await play(n, pad);
    }
    const marks = [
      916, 991, 1024, 1032, 1044, 1059, 1064, 1069, 1072, 1075, 1077, 1079, 1081, 1083, 1085, 1088, 1092,
      1103, 1113, 1122, 1141, 1179,
    ];
    async function check(t) {
      const state = await read();
      console.log(
        gpu,
        state.tick,
        state.distance.toFixed(3),
        state.frontLift.toFixed(3),
        state.skim,
        state.skimWet,
        state.bestSkim,
        state.skimNotice,
      );
      assert.equal(state.phase, 1);
      assert.equal(state.tick, t + offset);
      assert.equal(state.direct, +direct);
      if (t >= 1122) {
        assert.equal(state.skim, skim ? 3 : 4);
        assert.equal(state.manuals, +skim);
        assert.equal(state.newSkim, +skim);
        assert.equal(state.bestSkim, skim ? (direct ? 694 : 713) : 0);
        if (skim) {
          assert.ok(state.skimGain > 1.25);
          assert.ok(state.skimWet >= 6);
          assert.equal(state.skimNotice > 0, true);
        }
      }
      return state;
    }
    async function record() {
      if (film) {
        const frames = steps.reduce((n, s) => n + s.frames, 0);
        await call(
          'frame',
          { op: 'video', steps, frames, path: join(dir, name + '-' + gpu + '.mp4') },
          cart.session,
        );
        console.log('Recorded', frames);
      }
    }
    // One uninterrupted controller run. The viewer can play both passes
    // in-game by holding Display and Camera, then tapping Camera for Orbit.
    if (tour) {
      async function view(label, expected = {}) {
        if (film) return;
        const s = await read();
        console.log(
          label,
          s.tick,
          s.distance.toFixed(2),
          s.highlight,
          s.replay,
          s.lens,
          s.camera,
          s.replayHUD,
        );
        for (const [k, v] of Object.entries(expected)) assert.equal(s[k], v, label + '.' + k);
        await shoot(label);
      }
      await roll(210, pedal);
      await view('ridge', { camera: 0, hidden: 1 });
      await roll(290, pedal);
      await view('drop');
      await roll(2, { ...pedal, r: true });
      await roll(52, pedal);
      await view('approach', { camera: 1 });
      await roll(3, { ...pedal, l: true });
      await roll(115, pedal);
      if (!film) await check(1032);
      await view('cue', { hidden: 0 });
      await roll(47, { ...pedal, west: true });
      await view('wheel', { skim: 1 });
      await roll(6, { ...pedal, west: true });
      await roll(58, pedal);
      if (!film) await check(1143);
      await view('reward', { skim: 3, bestSkim: 713 });
      await roll(36, pedal);
      await roll(22, { ...pedal, l: true, r: true });
      const track = { replay: 1, lens: 2, camera: 1, replayRun: 1 };
      if (!film) {
        const s = await read();
        assert.ok(s.highlight >= 1074 && s.highlight <= 1084);
        assert.equal(s.tick, s.highlight - 76);
      }
      await view('highlight', { ...track, replayHUD: 1 });
      await roll(59);
      await roll(2, { l: true });
      await roll(91);
      await view('crux', { ...track, replayHUD: 0 });
      await roll(120);
      await view('bank', track);
      // Start another view from the same moment without advancing the race.
      await roll(2, { l: true });
      await roll(1, { l: true, r: true });
      await roll(97);
      await view('orbitIn', { ...track, lens: 0 });
      await roll(58);
      await view('lift', { ...track, lens: 0, skim: 1 });
      await roll(48);
      await roll(22, { left: true });
      await roll(84);
      await view('orbitOut', { ...track, lens: 0 });
      await roll(22);
      await roll(2, { l: true });
      await roll(54);
      await roll(1, pedal);
      await view('back', { replay: 0, camera: 1, tick: 1200, bestSkim: 713 });
      await roll(33, pedal);
      await roll(3, { ...pedal, l: true });
      await roll(4, pedal);
      await roll(2, { ...pedal, r: true });
      await roll(45, pedal);
      await view('summit', { camera: 2, hidden: 1 });
      await roll(119, pedal);
      await view('edge');
      await record();
      const live = await read();
      assert.equal(live.replay, 0);
      assert.equal(live.tick, 1406);
      assert.equal(live.bestSkim, 713);
      assert.equal(live.camera, 2);
      return;
    }
    for (const t of marks) {
      const jump = skim && t > 1032 && t <= 1085;
      await roll(t + offset - now, jump ? { ...pedal, west: true } : pedal);
      now = t + offset;
      if (film) continue;
      const s = await check(t);
      if (skim && [1075, 1077, 1079, 1081].includes(t)) {
        assert.equal(s.skim, 1);
        assert.equal(s.rear, 1);
        assert.ok(s.frontLift > 0.39);
      }
      await shoot(t);
    }
    await roll(22, { ...pedal, l: true });
    await roll(41, { north: true });
    await roll(3);
    await roll(3, { l: true });
    await roll(2);
    if (!film) {
      const m = await read();
      assert.equal(m.tick, 1079 + offset);
      assert.equal(m.replay, 1);
      const first = await shoot('orbit');

      await roll(43, { west: true });
      await roll(8, { north: true });
      await roll(2);
      const last = await shoot('repeat');
      assert.equal((await read()).tick, m.tick);
      assert.ok(readFileSync(first).equals(readFileSync(last)), 'orbit picture must survive backward seek');
    }
    for (let i = 0; i < 2; i++) {
      await roll(2, { r: true });
      await roll(2);
      if (!film) await shoot('lens' + i);
    }
    await roll(28, { north: true });
    await roll(2);
    await roll(1, { west: true });
    for (const n of [132, 15, 8, 6, 3, 5, 18, 60, 116, 49]) {
      await roll(n);
      if (!film && n < 50) {
        const s = await read();
        await shoot('pass-' + s.tick);
      }
    }
    await record();
    const replay = await read();
    assert.equal(replay.tick, 1200 + offset);
    assert.equal(replay.replay, 1);
    assert.equal(replay.skim, skim ? 3 : 4);
    await play(2, pedal);
    const live = await read();
    assert.equal(live.replay, 0);
    assert.equal(live.bestSkim, skim ? (direct ? 694 : 713) : 0);
  });
  if (!film && skim)
    await launch(async menu => {
      assert.equal(menu.bestSkim, direct ? 0 : 713);
      await tap('north');
      assert.equal((await read()).bestSkim, direct ? 694 : 0);
      if (!direct) await tap('north');
      await tap('west');
      assert.equal((await read()).guide, 1);
      await shoot('mark', false);
      console.log('The skim survived cold load, with a separate record for each steering mode.');
    });
} finally {
  rmSync(scratch, { recursive: true, force: true });
}
