import assert from 'node:assert/strict';
import {
  constants,
  copyFileSync,
  existsSync,
  mkdirSync,
  mkdtempSync,
  readFileSync,
  rmdirSync,
  unlinkSync,
} from 'node:fs';
import { call, cartPath, openCart, ROOT } from './lib/romdev.mjs';
import { trace, rideTo, runMovie } from './foreshore-trace.mjs';
import { readPng } from './lib/png.mjs';

const args = process.argv.slice(2);
const hosts = args.filter((a) => !a.startsWith('--'));
const previous = args.find((a) => a.startsWith('--from-cart='))?.slice('--from-cart='.length);
const gallery = args.includes('--gallery');
const directory = ROOT + '/out/gate/foreshore/sling';
mkdirSync(directory, { recursive: true });
const pack = trace('foreshore-pack');
// Two real opportunities on the original Pack line. Take Mint around
// the outside, then exit Violet's wake on the approach to the port.
function pass(i) {
  const buttons = { ...pack[i] };
  if (i === 7 || (i >= 165 && i < 170)) {
    delete buttons.right;
    delete buttons.left;
    buttons[i === 7 ? 'left' : 'right'] = true;
  }
  if (i < 7 || (i >= 153 && i < 165)) buttons.up = true;
  if ([32, 64, 99, 140, 174, 195].includes(i)) buttons.north = true;
  if (i >= 69 && i < 77) buttons.r = true;
  if (i === 109 || i === 138) buttons.down = true;
  return buttons;
}
// In this Rail view the front axle casts a shadow on the first
// ivory row. The old raised chequerboard was uniformly bright and
// covered the tyre and deck shadows as they crossed the finish.
function finishPaint(file) {
  const { w, h, rgb } = readPng(file);
  assert.deepEqual([w, h], [1920, 1080]);
  function sample(left, top, width, height) {
    let sum = 0;
    let squares = 0;
    for (let y = top; y < top + height; y++) {
      for (let x = left; x < left + width; x++) {
        const i = 3 * (w * y + x);
        const v = (rgb[i] + rgb[i + 1] + rgb[i + 2]) / 3;
        sum += v;
        squares += v * v;
      }
    }
    const mean = sum / (width * height);
    return { mean, deviation: Math.sqrt(Math.max(0, squares / (width * height) - mean * mean)) };
  }
  const ink = sample(1082, 769, 44, 24);
  const ivory = sample(935, 787, 66, 20);
  const axle = sample(1031, 721, 45, 12);
  assert(ivory.mean > 155 && ivory.mean - ink.mean > 75, 'Missing finish strip');
  assert(axle.mean > ink.mean + 15 && axle.mean < ivory.mean - 26, 'Lost wheel shadow on finish strip');
  assert(ivory.deviation > 3, 'Flat finish paint hid the stone texture');
}
const marks = { packBest: 1245, packScore: 9225, packWins: 1 };
const won = {
  mode: 5,
  phase: 2,
  ticks: 1245,
  points: 9225,
  packRank: 1,
  slingWon: 2,
  slingSpent: 12,
  ...marks,
};
const expected = [
  [13, 1, 3],
  [36, 2, 3],
  [43, 3, 3],
  [61, 4, 3],
  [95, 4, 3],
  [124, 5, 3],
  [214, 0],
  [352, 0],
  [442, 0],
  [615, 0],
  [638, 0],
  [775, 0],
  [868, 0],
  [933, 1, 2],
  [967, 2, 2],
  [991, 3, 2],
  [1008, 4, 2],
  [1097, 4, 2],
  [1128, 5, 2],
  [1227, 0],
];
for (const gpu of hosts.length ? hosts : ['gl', 'webgpu']) {
  const scratch = mkdtempSync(directory + '/run-');
  const cart = scratch + '/foreshore.wasc';
  const shot = (name) => directory + '/' + name + '-' + gpu + '.png';
  let h;
  const play = async (frames, input = {}) => {
    await call('input', { op: 'set', ports: [input] }, h.session);
    await h.step(frames);
  };
  const tap = async (button) => {
    await play(1, { [button]: true });
    await play(1);
  };
  const enter = async (source = cartPath('foreshore')) => {
    const restoring = Boolean(h);
    await h?.close();
    h = undefined;
    copyFileSync(source, cart, constants.COPYFILE_FICLONE);
    h = await openCart('foreshore', { gpu, seed: null, tag: 'foreshore-sling', load: { path: cart } });
    if (restoring) assert.equal(h.loaded.saveRestored, true);
    await play(16);
  };
  const check = async (name, want = {}, still = false) => {
    const raw = await h.state();
    const s = Object.fromEntries(
      Object.entries(raw)
        .filter(([k]) => k.startsWith('game.'))
        .map(([k, v]) => [k.slice(5), v]),
    );
    console.log(
      gpu,
      name,
      s.phase,
      s.ticks,
      s.slingState,
      s.slingTarget,
      s.slingFault,
      s.slingWon,
      s.points,
      s.reviewTicks,
      s.drillTicks,
    );
    for (const [key, value] of Object.entries(want)) assert.deepEqual(s[key], value, name + ' ' + key);
    if (/^run\d|^rail\d|^still$|^forward$/.test(name)) {
      const elapsed = (s.review ? s.reviewTicks : s.ticks) / 60;
      const launchEast = 169 + Math.sin(1.377) * (4.57 * elapsed - 98.37);
      assert(Math.abs(s.launchEast - launchEast) < 0.001, name + ' launch ' + s.launchEast);
    }
    if (still) await h.shot(shot(name));
    return s;
  };
  try {
    let saved = {};
    if (previous) {
      const line = trace('foreshore-knockout');
      await enter(previous);
      await tap('east');
      await tap('up');
      await play(1, { south: true });
      await rideTo(h, (i) => line[i], 0, line.length * 6);
      const old = await check('former', { mode: 8, phase: 2, cuts: 4, ticks: 2553, points: 9050 });
      assert.deepEqual(
        old.courseMarks.slice(10).map((v) => v >>> 16),
        [625, 1214, 2050, 2553, 1, 1],
      );
      saved = { courseMarks: old.courseMarks };
    }
    await enter();
    if (args.includes('--film')) {
      const steps = [
        { frames: 32 },
        { frames: 1, east: true },
        { frames: 85 },
        { frames: 1, south: true },
        ...pack.map((_, i) => ({ frames: 6, ...pass(i) })),
        { frames: 133 },
        { frames: 1, west: true },
        { frames: 1, up: true },
        { frames: 1244 },
      ];
      await runMovie(h, directory + '/slingshot-' + gpu + '.mp4', steps, 0, 61, pass);
      await check('film', won);
      continue;
    }
    await check('title', { ...saved, mode: 0, phase: 0 }, true);
    await tap('east');
    await check('menu', { mode: 5, phase: 0 }, true);
    if (!gallery) {
      const clean = { ...saved, mode: 5, phase: 0, packBest: 0, packWins: 0, packScore: 0, guide: 5 };
      await play(1, { north: true });
      await play(72);
      await check('demoReady', { ...clean, review: 1, reviewTicks: 36, reviewRate: 2, replaySling: 2 }, true);
      await play(228);
      await check('demoEnd', { ...clean, reviewTicks: 150, replaySlingWon: 1, reviewPoints: 2125 }, true);
      await play(1, { down: true });
      await play(90);
      await play(16, { south: true, up: true });
      await play(2, { south: true });
      await check('lessonMiss', { ...clean, drill: 4, drillTries: 1, drillTicks: 9, drillSlingWon: 0 }, true);
      await play(1, { down: true });
      await play(90);
      await play(68, { south: true, up: true });
      await check('lessonCharge', { ...clean, drill: 2, drillTicks: 34, drillSling: 2 }, true);
      await play(16, { south: true, up: true });
      await play(24, { south: true, left: true });
      await play(48, { south: true });
      await play(12, { south: true, right: true });
      await play(24, { south: true, right: true, west: true });
      await check('lessonCorner', { ...clean, drill: 2, drillTicks: 96, drillSling: 4 }, true);
      await play(24, { south: true, right: true, west: true });
      await play(12, { south: true, right: true });
      await check(
        'lessonWin',
        { ...clean, drill: 3, drillTries: 2, drillTicks: 114, drillSlingWon: 1, drillPoints: 2125 },
        true,
      );
      await play(18);
    }
    await play(1, { south: true });
    if (args.includes('--lesson')) {
      await check('raceStart', {
        ...saved,
        phase: 1,
        mode: 5,
        drill: 0,
        review: 0,
        guide: 0,
        packBest: 0,
        packWins: 0,
      });
      continue;
    }
    let tick = 0;
    for (const [target, state, rider] of expected) {
      // Feed the physical left trigger for Mint, and its digital
      // alternate for Violet. A low analogue value must stay idle.
      while (tick < Math.min(42, target)) {
        const i = Math.floor(tick / 6);
        const n = Math.min(target - tick, 6 - (tick % 6));
        const { up, ...buttons } = pass(i);
        await play(n, { ...buttons, axes: { lt: 0.81 } });
        tick += n;
      }
      tick = await rideTo(h, pass, tick, target);
      const s = await check(
        'run' + tick,
        {
          ...saved,
          phase: 1,
          ticks: tick,
          slingState: state,
          ...(rider !== undefined ? { slingTarget: rider } : {}),
        },
        gallery || [36, 95, 124, 615, 775, 967, 1008, 1128].includes(tick),
      );
      assert.equal(s.droplets, 0);
      if (tick === 615) assert(s.dust > 0 && s.dust <= 700);
      if (tick === 775) assert(s.visor === 1 && Math.abs(s.helmetGap - 0.014) < 0.0001);
      if (tick === 868) assert.equal(s.visor, 0);
      if (tick === 36) assert(s.slingFold > 0.87 && s.slingLoad === 24);
      if (tick === 61) assert(s.slingRush > 0.67 && s.slingLaunch > 0.59);
      if (tick === 124) assert.equal(s.slingWon, 1);
      if (tick === 1128) assert.equal(s.slingWon, 2);
    }
    await rideTo(h, pass, tick, pack.length * 6);
    const v = await check('finish', { ...saved, ...won }, true);
    for (const key of ['pushGap', 'kneeError', 'elbowError', 'soleGap', 'handGap', 'wheelGap', 'rimGap']) {
      const limit = key === 'rimGap' ? 0.002 : key === 'wheelGap' ? 0.001 : 0.0004;
      assert(v[key] < limit, key + ' ' + v[key]);
    }
    await play(1, { west: true });
    await play(1, { up: true });
    tick = 1;
    for (const target of gallery
      ? [21, 36, 62, 92, 132, 233, 335, 441, 542, 611, 638, 682, 807, 933, 967, 1010, 1074, 1117, 1191, 1245]
      : [36, 62, 611, 967, 1010]) {
      if (!gallery)
        while (target - tick >= 181) {
          await tap('right');
          tick += 181;
        }
      await play(target - tick);
      tick = target;
      await check(
        'rail' + tick,
        {
          ...saved,
          ...won,
          review: 1,
          reviewTicks: tick,
          reviewHidden: 1,
          replaySlingWon: tick < 118 ? 0 : tick < 1100 ? 1 : 2,
        },
        true,
      );
    }
    if (gallery) {
      finishPaint(shot('rail1245'));
      continue;
    }
    await tap('south');
    const paused = { ...saved, ...won, reviewPaused: 1, reviewTicks: 1010, replaySling: 4 };
    await check('still', paused, true);
    await tap('left');
    await check('back', { reviewTicks: 1009 });
    await tap('right');
    await check('forward', paused, true);
    assert(readFileSync(shot('still')).equals(readFileSync(shot('forward'))), 'Reverse seek moved the pass');
    await play(1, { down: true });
    await play(90);
    await check(
      'takeover',
      { ...saved, ...won, drill: 2, drillTicks: 1010, drillSling: 4, drillSlingWon: 1 },
      true,
    );
    await rideTo(h, pass, 1010, 1245);
    await check('repeat', {
      ...saved,
      ...won,
      drill: 3,
      drillTicks: 1245,
      drillSlingWon: 2,
      drillPoints: 9225,
    });
    await tap('east');
    await tap('east');
    await play(1, { south: true });
    await play(10, { south: true, axes: { lt: 0.1 } });
    await check('unarmed', { ...marks, slingState: 0, slingLoad: 0, slingWon: 0 });
    await play(8, { south: true, axes: { lt: 0.93 } });
    await play(2, { south: true });
    await check('early', { ...saved, ...marks, slingState: 6, slingFault: 1, slingWon: 0 }, true);
    await play(220, { south: true, right: true });
    await check('off', { ...saved, ...marks, phase: 4, slingWon: 0 });
    await enter();
    await check('loaded', { ...saved, ...marks, mode: 0, phase: 0 });
  } finally {
    await h?.close();
    if (existsSync(cart)) unlinkSync(cart);
    rmdirSync(scratch);
  }
}
