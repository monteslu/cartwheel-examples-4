import assert from 'node:assert/strict';
import { constants, copyFileSync, existsSync, mkdirSync, mkdtempSync, rmdirSync, unlinkSync } from 'node:fs';
import { call, cartPath, openCart, ROOT } from './lib/romdev.mjs';
import { trace, rideTo, runMovie } from './foreshore-trace.mjs';

const dir = ROOT + '/out/gate/foreshore/jam';
mkdirSync(dir, { recursive: true });
const args = process.argv.slice(2);
const previous = args.find((a) => a.startsWith('--from-cart='))?.slice('--from-cart='.length);
const hosts = args.filter((a) => !a.startsWith('--'));
const line = trace('foreshore-jam');
const cuts = new Set([0, 102, 175, 256, 320, 401]);
const ride = (i) => (cuts.has(i) ? { ...line[i], north: true } : line[i]);
const record = { jamHigh: 9624, jamRecord: 10 };
const won = {
  ...record,
  mode: 7,
  phase: 2,
  ticks: 2758,
  points: 9624,
  medal: 3,
  jamZones: 10,
  jamLanded: 10,
  jamPerfect: 10,
  jamChain: 10,
  jamLast: 974,
};
const splits = (state) => state.courseMarks.map((word) => word & 65535);
const corners = (state) => state.courseMarks.map((word) => word >>> 16);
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
    h = await openCart('foreshore', { gpu, seed: null, tag: 'foreshore-jam', load: { path: cart } });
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
      s.jamLanded,
      s.jamPressure,
      s.drill,
      s.drillTicks,
      s.trialBest,
    );
    for (const [key, value] of Object.entries(expected)) assert.deepEqual(s[key], value, name + ' ' + key);
    if (shot) await h.shot(dir + '/' + name + '-' + gpu + '.png');
    return s;
  };
  const trial = async (line, time, count) => {
    await tap('left');
    await tap('left');
    await play(1, { south: true });
    await rideTo(h, (i) => line[i], 0, line.length * 6);
    return check('slalom' + time, {
      phase: 2,
      mode: 3,
      clock: time,
      trialBest: time,
      trialCount: count,
      hasGhost: 1,
    });
  };
  try {
    if (args.includes('--film')) {
      await load();
      await runMovie(
        h,
        dir + '/slide-jam-' + gpu + '.mp4',
        [
          { frames: 28 },
          { frames: 3, left: true },
          { frames: 4 },
          { frames: 3, up: true },
          { frames: 52 },
          { frames: 1, south: true },
        ],
        line.length,
        149,
        ride,
      );
      contact(await check('jamFilm', won));
      continue;
    }
    // A save made by the previous cart must retain every Slalom split
    // and its ghost on upgrade. Both classes then improve independently.
    if (previous) {
      await load(previous);
      await trial(trace('foreshore-ghost'), 2495, 1);
    }
    await load();
    const legacy = previous
      ? { trialBest: 2495, trialCount: 1, hasGhost: 1 }
      : { trialBest: 0, trialCount: 0, hasGhost: 0 };
    const start = await check('title', { ...legacy, mode: 0, phase: 0, jamHigh: 0, jamRecord: 0 }, true);
    assert.equal(start.courseMarks.length, 16);
    assert.deepEqual(
      splits(start),
      previous
        ? [177, 285, 486, 682, 850, 1027, 1178, 1310, 1476, 1644, 1795, 1945, 2127, 2251, 2344, 2438]
        : Array(16).fill(0),
    );
    assert(corners(start).every((v) => v === 0));
    await tap({ axes: { rt: 0.96 } });
    await check('challenge', { mode: 7, phase: 0 }, true);

    // Watch a turn and switch to the other example without leaving
    // the title. Crossing the finish is unnecessary for either lesson.
    const safe = { ...legacy, courseMarks: start.courseMarks, jamHigh: 0, jamRecord: 0 };
    await tap('down');
    await check('gloveDemo', { ...safe, review: 1, reviewRate: 2, guide: 3, guideStart: 156 });
    await tap('west');
    await check('switchExample', { ...safe, guide: 4, guideStart: 428 });
    await tap('west');
    await play(197);
    await check('gloveExample', { ...safe, guide: 3, reviewTicks: 255 }, true);
    await play(125);
    await check('firstEnd', { ...safe, reviewPaused: 1, reviewTicks: 310, reviewPoints: 928 });
    // One nudge, then centre the stick, slide through orange and
    // release between the stripes. Both lessons run at half speed.
    const lesson = async (right, stand) => {
      const mark = right ? 428 : 156;
      const steer = right ? { right: true } : { left: true };
      const slide = { south: true, west: true, ...(stand ? { l: true } : {}) };
      await play(1, { down: true });
      await play(90);
      await check('ready' + mark, { ...safe, drill: 2, drillTicks: mark, drillCorner: right ? 2 : 1 });
      await play(94, { south: true });
      await play(10, { south: true, ...steer });
      await play(48, { ...slide, ...steer });
      await check('turn' + mark, { ...safe, drill: 2, drillTicks: mark + 76 }, right || !stand);
      await play(right ? 98 : 118, slide);
      if (right === stand)
        await check('blue' + mark, { ...safe, drill: 2, drillTicks: mark + (right ? 125 : 135) }, true);
      await play(30, { south: true });
      await play(2);
    };
    // A good slide in the wrong stance gets a correction and a retry.
    await lesson(false, true);
    const wrong = await check('wrongStyle', { ...safe, drill: 4, drillTries: 1 }, true);
    assert(wrong.drillScore > 0);
    await lesson(false, false);
    await check('gloveLanded', { ...safe, drill: 3, drillTries: 2, drillScore: 920 }, true);
    await tap('south');
    await play(187);
    await check('standExample', { ...safe, guide: 4, reviewTicks: 522 }, true);
    await lesson(true, true);
    await check('standLanded', { ...safe, drill: 3, drillTries: 1, drillScore: 959 }, true);
    await tap('south');
    await check('rideFromLessons', { ...safe, mode: 7, phase: 1, drill: 0, review: 0 });
    if (args.includes('--first-slides')) continue;
    await play(32, { south: true, axes: { rt: 0.53 } });
    const partial = await check('halfTrigger', { mode: 7, phase: 1 });
    assert(partial.jamPressure > 0.39 && partial.jamPressure < 0.61 && partial.standSlide > 0.91);
    await play(32, { south: true, axes: { rt: 0.99 } });
    const hard = await check('fullTrigger');
    assert(hard.jamPressure > 0.91 && Math.abs(hard.plant) > 0.87 && hard.standSlide < 0.01);
    await tap('east');
    await tap('up');
    await check('returnToOpen', { ...legacy, phase: 0, mode: 0, courseMarks: start.courseMarks });
    await tap('left');
    await tap('up');
    await check('digital', { mode: 7, phase: 0 });
    await play(1, { south: true });

    let tick = 0;
    for (const mark of [18, 126, 249, 294, 501, 559, 713, 965, 1185, 1691, 2347, line.length * 6]) {
      tick = await rideTo(h, ride, tick, mark);
      const s = await check(
        'jam' + mark,
        mark === line.length * 6 ? won : { mode: 7, phase: 1, ticks: mark },
        [18, 126, 249, 294, 501, 713, 1691, 2347].includes(mark),
      );
      contact(s);
      if (mark === 18) assert(s.floorPush > 0.99);
      if (mark === 249) {
        assert(s.plant < -0.9 && s.deckFlex > 0.005 && s.jamPressure === 1);
        assert(s.wrist < -0.95 && s.puckDown === 1);
      }
      if (mark === 501) {
        assert(s.standSlide > 0.95 && s.plant > 0.26 && s.plant < 0.41);
        assert(s.wrist > 0.3 && s.wrist < 0.37 && s.puckDown === 0);
      }
      if (mark === 559) assert(s.slideDistance > 32 && s.jamZones === 2 && s.jamChain === 2);
    }
    await play(89);
    const finish = await check('gold', { ...legacy, ...won, jamChoice: 0 }, true);
    assert.deepEqual(splits(finish), splits(start));
    assert.deepEqual(corners(finish).slice(10), Array(6).fill(0));
    assert.equal(
      corners(finish).reduce((a, b) => a + b),
      9624,
    );
    assert.equal(corners(finish)[0], 910);
    const saved = { ...legacy, ...record, courseMarks: finish.courseMarks };
    await tap('right');
    await play(1, { down: true });
    await play(90);
    const cue = await check('practice', { ...saved, drill: 2, drillCorner: 2, jamChoice: 1 }, true);
    const mark = cue.drillMark;
    assert(mark > 180 && mark < 485 && cue.drillTicks === mark);
    // The trace steers left six frames after the release. This last
    // correction must not immediately trigger the earlier-start button.
    await rideTo(h, (i) => line[i], mark, 564);
    await play(22);
    await check('landed', { ...saved, drill: 3, drillCorner: 2, drillScore: 953 }, true);
    await play(1, { south: true });
    await play(90);
    await play(284, { south: true });
    await check('missed', { ...saved, drill: 4, drillCorner: 2, drillScore: 0 }, true);
    await play(1, { left: true });
    await play(90);
    await check('earlier', { ...saved, drill: 2, drillMark: mark - 180, drillTicks: mark - 180 });
    await tap('east');
    await check('resume', { ...saved, review: 1, reviewPaused: 1, reviewTicks: mark - 180 });
    await tap('right');
    await check('nextFrame', { ...saved, reviewTicks: mark - 179 });
    await tap('east');
    await check('unchanged', { ...saved, ...won, review: 0 });
    await play(1, { west: true });
    await play(523);
    await check('replay', { ...saved, review: 1, reviewPoints: 910, reviewTicks: 523 }, true);
    await tap('east');
    // Release two ticks later to beat the first split by 22 points.
    // A failed run cannot save even this improved corner. Ride the
    // rest on the digital directions with both slide buttons up.
    await play(1, { south: true });
    await rideTo(h, (i) => line[i], 0, 282);
    await play(2, { south: true, west: true });
    await rideTo(h, (i) => line[i], 284, 294);
    await check('betterCorner', { ...saved, phase: 1, points: 932, jamLast: 932 });
    await rideTo(
      h,
      (i) => {
        const controls = { ...line[i - 49] };
        delete controls.west;
        delete controls.l;
        return controls;
      },
      294,
      2994,
    );
    await check('unranked', { ...saved, phase: 3, points: 932, jamLanded: 1, medal: 0 }, true);
    await load();
    await check('restored', { ...saved, mode: 0, phase: 0 });
    const count = legacy.trialCount + 1;
    const best = await trial(trace('foreshore-slalom'), 2483, count);
    assert.deepEqual(corners(best), corners(finish));
    // The final gate is 29 metres short of the finish, so the last
    // split should still be 57 ticks faster than the full run.
    assert.deepEqual(
      splits(best),
      [172, 279, 477, 672, 840, 1016, 1167, 1299, 1465, 1633, 1784, 1934, 2116, 2240, 2333, 2426],
    );
    await load();
    await check('newGhost', {
      ...record,
      mode: 0,
      phase: 0,
      trialBest: 2483,
      trialCount: count,
      hasGhost: 1,
      courseMarks: best.courseMarks,
    });
  } finally {
    await h?.close();
    if (existsSync(cart)) unlinkSync(cart);
    rmdirSync(scratch);
  }
}
