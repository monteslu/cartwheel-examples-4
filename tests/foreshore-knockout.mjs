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

const dir = ROOT + '/out/gate/foreshore/knockout';
mkdirSync(dir, { recursive: true });
const args = process.argv.slice(2);
const previous = args.find((a) => a.startsWith('--from-cart='))?.slice('--from-cart='.length);
const hosts = args.filter((a) => !a.startsWith('--'));
const line = trace('foreshore-knockout');
const close = new Set([19, 71, 106, 185, 224, 293, 359, 388, 403]);
const visor = new Set([132, 174, 305, 342]);
const ride = (i) => ({
  ...line[i],
  ...(close.has(i) ? { north: true } : {}),
  ...(visor.has(i) ? { down: true } : {}),
  ...(i >= 109 && i <= 120 ? { r: true } : {}),
});
const won = {
  mode: 8,
  phase: 2,
  ticks: 2553,
  points: 9050,
  packRank: 1,
  cuts: 4,
  safe: 4,
  outMask: 15,
  cutPlace: [3, 2, 2, 1],
  cutOut: [3, 1, 2, 0],
};
const high = (s) => s.courseMarks.map((word) => word >>> 16);
const low = (s) => s.courseMarks.map((word) => word & 65535);
const contact = (state) => {
  for (const key of ['pushGap', 'kneeError', 'elbowError', 'soleGap', 'handGap', 'wheelGap', 'rimGap']) {
    const limit = key === 'rimGap' ? 0.002 : key === 'wheelGap' ? 0.001 : 0.0004;
    assert(state[key] < limit, key + ' ' + state[key]);
  }
};
for (const gpu of hosts.length ? hosts : ['gl', 'webgpu']) {
  const scratch = mkdtempSync(dir + '/run-');
  const cart = scratch + '/foreshore.wasc';
  let h;
  const play = async (frames, buttons = {}) => {
    await call('input', { op: 'set', ports: [buttons] }, h.session);
    await h.step(frames);
  };
  const tap = async (key) => {
    await play(1, typeof key === 'string' ? { [key]: true } : key);
    await play(1);
  };
  const load = async (source = cartPath('foreshore')) => {
    const reload = Boolean(h);
    await h?.close();
    h = undefined;
    copyFileSync(source, cart, constants.COPYFILE_FICLONE);
    h = await openCart('foreshore', { gpu, seed: null, tag: 'foreshore-knockout', load: { path: cart } });
    if (reload) assert.equal(h.loaded.saveRestored, true);
    await play(15);
  };
  const check = async (name, expected = {}, shot = false) => {
    const state = await h.state();
    const s = Object.fromEntries(
      Object.entries(state)
        .filter(([k]) => k.startsWith('game.'))
        .map(([k, v]) => [k.slice(5), v]),
    );
    console.log(
      gpu,
      name,
      s.mode,
      s.phase,
      s.ticks,
      s.points,
      s.cuts,
      s.packRank,
      s.drill,
      s.drillTicks,
      s.trialBest,
    );
    for (const [key, value] of Object.entries(expected)) assert.deepEqual(s[key], value, name + ' ' + key);
    const keep =
      args.includes('--gallery') ||
      !/^(down|rail)/.test(name) ||
      ['down694', 'down1197', 'down2041', 'down2542', 'rail226', 'rail619', 'rail1117', 'rail2548'].includes(
        name,
      );
    if (shot && keep) await h.shot(dir + '/' + name + '-' + gpu + '.png');
    return s;
  };

  const trial = async (path, best, count) => {
    const slalom = trace(path);
    await tap('left');
    await tap('left');
    await play(1, { south: true });
    await rideTo(h, (i) => slalom[i], 0, slalom.length * 6);
    return check('trial' + best, {
      mode: 3,
      phase: 2,
      clock: best,
      trialBest: best,
      hasGhost: 1,
      trialCount: count,
    });
  };
  try {
    const old = previous
      ? { trialBest: 2495, trialCount: 1, hasGhost: 1, jamHigh: 9624, jamRecord: 10 }
      : { trialBest: 0, trialCount: 0, hasGhost: 0, jamHigh: 0, jamRecord: 0 };
    let before;
    if (previous) {
      // Use the previous cart's own race and save paths. The ghost
      // and all 26 scores and splits must survive the upgrade.
      await load(previous);
      const slalom = await trial('foreshore-ghost', 2495, 1);
      await tap('east');
      await tap({ axes: { rt: 0.96 } });
      await play(1, { south: true });
      const jam = trace('foreshore-jam');
      await rideTo(h, (i) => jam[i], 0, jam.length * 6);
      before = await check('previous', { ...old, mode: 7, phase: 2 });
      assert.deepEqual(low(before), low(slalom));
      assert.equal(
        high(before).reduce((a, b) => a + b),
        9624,
      );
    }
    await load();
    if (args.includes('--film')) {
      await runMovie(
        h,
        dir + '/knockout-' + gpu + '.mp4',
        [
          { frames: 22 },
          { frames: 1, east: true },
          { frames: 31 },
          { frames: 1, up: true },
          { frames: 73 },
          { frames: 1, south: true },
        ],
        line.length,
        150,
        ride,
      );
      contact(await check('knockoutFilm', won));
      continue;
    }
    const title = await check('title', {
      ...old,
      mode: 0,
      phase: 0,
      courseMarks: before?.courseMarks ?? Array(16).fill(0),
    });
    assert.deepEqual(high(title).slice(10), Array(6).fill(0));
    await check('open', { mode: 0 }, true);
    await tap('east');
    await check('pack', { mode: 5, phase: 0 }, true);
    await tap('up');
    await check('knockout', { mode: 8, phase: 0 }, true);
    if (args.includes('--angles')) {
      let t = 0;
      for (const frame of [104, 228, 377, 449, 563, 727, 903, 1017]) {
        await play(frame - t);
        t = frame;
        await check('menu' + frame, { mode: 8, phase: 0 }, true);
      }
    }
    await tap('up');
    await check('back', { mode: 5, phase: 0 });
    await tap('up');
    await play(1, { south: true });
    await check('start', { mode: 8, phase: 1, packRank: 5 }, true);
    let tick = 0;
    for (const t of [
      62, 165, 278, 471, 589, 617, 632, 694, 847, 1134, 1152, 1197, 1231, 1496, 1796, 2013, 2041, 2064, 2305,
      2496, 2542,
    ]) {
      tick = await rideTo(h, ride, tick, t);
      await check('down' + t, { mode: 8, phase: 1, ticks: t }, true);
    }
    await rideTo(h, ride, tick, line.length * 6);
    const win = await check('finish', {}, true);
    console.log(
      'result',
      JSON.stringify({
        place: win.cutPlace,
        out: win.cutOut,
        time: win.cutTime,
        at: win.cutAt,
        margin: win.cutMargin,
        marks: win.courseMarks,
      }),
    );
    contact(await check('victory', { ...won, ...old, cutChoice: 3 }));
    assert.deepEqual(win.cutTime, [625, 1214, 2050, 2553]);
    assert.deepEqual(win.cutAt, [625, 1219, 2050, 2553]);
    assert(win.cutMargin[3] > 0 && win.cutMargin[3] < 0.05);
    assert.deepEqual(low(win), low(title));
    assert.deepEqual(high(win), [...high(title).slice(0, 10), ...win.cutTime, 1, 1]);
    const saved = { ...old, courseMarks: win.courseMarks };
    await play(143);
    await check('salute', won, true);
    await play(1, { west: true });
    await play(1, { up: true });
    tick = 1;
    const angles = [
      91, 178, 215, 226, 247, 416, 549, 597, 619, 732, 1117, 1273, 1692, 2064, 2289, 2342, 2548,
    ];
    for (const goal of args.includes('--gallery') ? angles : [226, 619, 1117, 2548]) {
      // Scrub the standard check from one decisive pass to the next.
      // The gallery plays the full replay without seeking.
      if (!args.includes('--gallery')) {
        while (goal - tick >= 181) {
          await tap('right');
          tick += 181;
        }
      }
      await play(goal - tick);
      tick = goal;
      await check('rail' + tick, { reviewTicks: tick, reviewHidden: 1, review: 1 }, true);
    }
    if (args.includes('--gallery')) continue;
    const paused = { ...won, ...saved, reviewTicks: 2548, reviewHidden: 1, reviewPaused: 1, reviewCuts: 3 };
    await tap('south');
    await check('still', paused, true);
    await tap('left');
    await check('rewind', { ...saved, reviewTicks: 2547, reviewPaused: 1 });
    await tap('right');
    await check('restore', paused, true);
    const read = (name) => readFileSync(dir + '/' + name + '-' + gpu + '.png');
    assert(read('still').equals(read('restore')), 'rider pose or lighting changed on reverse seek');
    await tap('east');
    // Relive the penultimate cut. Repeating its input should reproduce
    // the split. Unranked attempts cannot touch the recorded final.
    await tap('left');
    const mark = win.cutTime[2] - 240;
    await play(1, { down: true });
    await play(90);
    await check(
      'line',
      { ...saved, drillBeam: 3, cutChoice: 2, drill: 2, drillMark: mark, drillTicks: mark },
      true,
    );
    // Down is a visor camera change in a race and a restart in a
    // drill. Replay steering, tuck and slide inputs on their own.
    await rideTo(h, (i) => line[i], mark, win.cutTime[2]);
    await check('through', { ...saved, drillBeam: 3, drill: 3, drillTicks: win.cutTime[2] }, true);
    // A lingering carve should not seek behind the handover. A
    // distinct retry press must work even during that short window.
    await play(1, { left: true });
    await check('steady', { ...saved, drill: 3, drillTicks: win.cutTime[2] });
    await play(1, { south: true });
    await check('repeat', { ...saved, drill: 1, drillTries: 2, drillMark: mark });
    await play(90);
    await play(320, { l: true });
    await check('out', { ...saved, drillBeam: 3, drill: 4 }, true);
    await play(1, { left: true });
    await play(90);
    await check('earlier', {
      ...saved,
      drillBeam: 3,
      drill: 2,
      drillMark: mark - 180,
      drillTicks: mark - 180,
    });
    await tap('east');
    await check('fork', { ...saved, review: 1, reviewTicks: mark - 180, reviewPaused: 1 });
    await tap('east');
    await check('sameWin', { ...won, ...saved, review: 0, drill: 0 });
    // Brake for one second. The other four cross Headland first.
    await play(1, { south: true });
    await rideTo(
      h,
      (i) =>
        i < 10
          ? { l: true, ...(line[i].left ? { left: true } : line[i].right ? { right: true } : {}) }
          : line[i],
      0,
      660,
    );
    const loss = await check(
      'eliminated',
      { ...saved, mode: 8, phase: 3, packRank: 5, cuts: 1, safe: 0, cutChoice: 0 },
      true,
    );
    assert(loss.cutMargin[0] < 0 && loss.cutOut[0] === 4 && loss.cutTime[0] === 0);
    await play(1, { down: true });
    await play(90);
    await check('lastChance', { ...saved, drill: 2, drillBeam: 1, drillMark: loss.cutAt[0] - 240 }, true);
    await tap('east');
    await tap('east');
    await play(1, { south: true });
    await play(32, { south: true, axes: { rt: 0.53 } });
    const half = await check('halfTrigger', { ...saved, mode: 8, phase: 1, puckDown: 0 });
    assert(half.jamPressure > 0.39 && half.jamPressure < 0.61 && half.standSlide > 0.91);
    await play(32, { south: true, axes: { rt: 0.99 } });
    const hard = await check('fullTrigger', { ...saved, mode: 8, phase: 1 });
    assert(hard.jamPressure > 0.91 && Math.abs(hard.plant) > 0.87 && hard.standSlide < 0.01);
    await play(49, { south: true, west: true, l: true });
    const stand = await check('digitalStand', { ...saved, puckDown: 0 });
    assert(stand.standSlide > 0.91 && stand.jamPressure > 0.39 && stand.jamPressure < 0.61);
    await play(174, { right: true, south: true });
    await check('shoulder', { ...saved, mode: 8, phase: 4, cuts: 0 }, true);
    await play(1, { down: true });
    await play(90);
    await check('fromStart', { ...saved, drill: 2, drillBeam: 0, drillTicks: 0, drillMark: 0 });
    await load();
    await check('saved', { ...saved, mode: 0, phase: 0 });
    // Updating a Slalom record should leave both other modes intact.
    const improved = await trial('foreshore-slalom', 2483, old.trialCount + 1);
    assert.deepEqual(high(improved), high(win));
    await load();
    await check('reloaded', {
      ...saved,
      mode: 0,
      phase: 0,
      courseMarks: improved.courseMarks,
      hasGhost: 1,
      trialBest: 2483,
      trialCount: old.trialCount + 1,
    });
  } finally {
    await h?.close();
    if (existsSync(cart)) unlinkSync(cart);
    rmdirSync(scratch);
  }
}
