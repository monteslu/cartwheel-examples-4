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

const route = trace('foreshore-pack');
const args = process.argv.slice(2);
const hosts = args.filter((arg) => !arg.startsWith('--'));
const first = args.includes('--first');
const film = args.includes('--film');
const previous = args.find((arg) => arg.startsWith('--from-cart='))?.slice('--from-cart='.length);
const dir = ROOT + '/out/gate/foreshore';
mkdirSync(dir, { recursive: true });
const lenses = new Set([22, 54, 83, 120, 158, 180]);
const input = (i) => (lenses.has(i) ? { ...route[i], north: true } : route[i]);
const podium = { packBest: 1251, packScore: 6950, packWins: 1 };
const result = {
  ...podium,
  mode: 5,
  phase: 2,
  packRank: 1,
  packTaken: 15,
  ticks: 1251,
  exits: 5,
  points: 6950,
  camera: 0,
};
for (const gpu of hosts.length ? hosts : ['gl', 'webgpu']) {
  const scratch = mkdtempSync(dir + '/pack-');
  const cart = scratch + '/foreshore.wasc';
  const load = async (source) => {
    if (source) copyFileSync(source, cart, constants.COPYFILE_FICLONE);
    return openCart('foreshore', { gpu, seed: null, tag: 'foreshore-pack', load: { path: cart } });
  };
  let h;
  const play = async (frames, keys = {}) => {
    await call('input', { op: 'set', ports: [keys] }, h.session);
    await h.step(frames);
  };
  const tap = async (name) => {
    await play(1, { [name]: true });
    await play(1);
  };
  const path = (name) => dir + '/' + name + '-' + gpu + '.png';
  const check = async (name, expected = {}, shot = false) => {
    const s = await h.state();
    console.log(
      gpu,
      name,
      s['game.phase'],
      s['game.mode'],
      s['game.ticks'],
      s['game.packRank'],
      s['game.packTaken'],
      s['game.points'],
      s['game.camera'],
      s['game.reviewTicks'],
    );
    for (const [k, v] of Object.entries(expected)) assert.equal(s['game.' + k], v, name + ' ' + k);
    if (shot) await h.shot(path(name));
    return s;
  };
  try {
    const wet = previous
      ? { rainBest: 2733, rainWins: 1, rainScore: 5450 }
      : { rainBest: 0, rainWins: 0, rainScore: 0 };
    if (previous) {
      // Write a real wet-road result before appending the Pack record.
      const rain = trace('foreshore-squall');
      h = await load(previous);
      await play(15);
      await tap('north');
      await play(1, { south: true });
      await rideTo(h, (i) => rain[i], 0, rain.length * 6);
      await check('previousWet', { ...wet, phase: 2, mode: 4 });
      await h.close();
      h = undefined;
    }
    h = await load(cartPath('foreshore'));
    if (previous) assert.equal(h.loaded.saveRestored, true);
    await play(15);
    await check('packOpen', { ...wet, mode: 0, phase: 0, packBest: 0, packScore: 0, packWins: 0 }, true);
    if (film) {
      // One continuous recording through the chequered flag and back
      // into Rail. Use the controller for the half-speed group slide.
      const filmSteps = [
        { frames: 49 },
        { frames: 1, east: true },
        { frames: 84 },
        { frames: 1, south: true },
        ...route.map((_, i) => ({ frames: 6, ...input(i) })),
        { frames: 141 },
        { frames: 1, west: true },
        { frames: 36 },
        { frames: 1, up: true },
        { frames: 488 },
        { frames: 1, west: true },
        { frames: 369 },
        { frames: 1, west: true },
        { frames: 1 },
        { frames: 1, west: true },
        { frames: 558 },
        { frames: 1, east: true },
      ];
      await runMovie(h, dir + '/pack-' + gpu + '.mp4', filmSteps, 0, 65, input);
      await check('packFilm', { ...result, review: 0, reviewTicks: 1251 });
      continue;
    }
    await tap('east');
    await check('packChosen', { mode: 5, phase: 0 });
    await tap('east');
    await check('packBack', { mode: 0, phase: 0 });
    await tap('east');
    await play(13);
    await check('packTitle', { mode: 5, phase: 0 }, true);
    await play(1, { south: true });
    await check('packGrid', { mode: 5, phase: 1, distance: 560, packRank: 5, packTaken: 0 }, true);
    let tick = 0;
    const log = new Map();
    for (const goal of [
      42, 98, 123, 148, 182, 273, 336, 421, 554, 611, 639, 658, 715, 786, 839, 913, 937, 986, 1041, 1075,
      1097, 1143, 1179, 1224,
    ]) {
      tick = await rideTo(h, input, tick, goal);
      const s = await check('group' + tick, { mode: 5, phase: 1, ticks: tick }, true);
      log.set(tick, s);
      if (first && tick === 182) break;
    }
    if (first) continue;
    await rideTo(h, input, tick, route.length * 6);
    const win = await check('packWin', result, true);
    console.log(gpu, 'sole gap and displacement', win['game.soleGap'], win['game.soleShift']);
    console.log(gpu, 'puck rim gap, board roll', win['game.rimGap'], win['game.deckRoll']);
    console.log(
      gpu,
      'wheel gap, slide puck lift and gap',
      win['game.wheelGap'],
      win['game.handAdjust'],
      win['game.handGap'],
    );
    assert(win['game.wheelGap'] < 0.001);
    assert(win['game.handGap'] < 0.0005 && win['game.handAdjust'] > 0.0004);
    assert(win['game.soleGap'] < 0.0003 && win['game.soleShift'] > 0.001);
    assert(win['game.rimGap'] < 0.002 && win['game.deckRoll'] > 0.08);
    assert(win['game.distance'] - win['game.rival'] > 2.5);
    // Two changes of position in one bend, then the last charge
    // from fourth to first in under three seconds.
    for (const [tick, rank] of [
      [123, 4],
      [182, 5],
      [986, 4],
      [1075, 3],
      [1097, 2],
      [1143, 1],
    ])
      assert.equal(log.get(tick)['game.packRank'], rank);
    if (!previous) {
      await play(152);
      await check('packSalute', result, true);
      await play(1, { west: true });
      await play(1, { up: true });
      tick = 1;
      for (const goal of [42, 98, 123, 182, 336, 611, 639, 658, 715, 786, 839, 986, 1041, 1097, 1143, 1179]) {
        await play(goal - tick);
        tick = goal;
        const s = log.get(goal);
        await check(
          'packRail' + goal,
          {
            ...result,
            reviewTicks: goal,
            reviewPackRank: s['game.packRank'],
            reviewPackTaken: s['game.packTaken'],
            reviewDistance: s['game.distance'],
            reviewX: s['game.x'],
            reviewPoints: s['game.points'],
          },
          true,
        );
      }
      const frame = {
        ...result,
        reviewPaused: 1,
        reviewHidden: 1,
        reviewTicks: 1179,
        reviewPackRank: 1,
        reviewPackTaken: 15,
      };
      await tap('south');
      await check('packPaused', frame, true);
      await tap('left');
      await check('packRewind', { reviewTicks: 1178, reviewPaused: 1 });
      await tap('right');
      await check('packRestored', frame, true);
      assert(
        readFileSync(path('packPaused')).equals(readFileSync(path('packRestored'))),
        'riders or moving shadows changed on a reverse seek',
      );
      await play(1, { down: true });
      await play(90);
      await check(
        'packFork',
        { ...result, drill: 2, drillMark: 1179, drillTicks: 1179, drillPackRank: 1, drillPackTaken: 15 },
        true,
      );
      await rideTo(h, input, 1179, 1251);
      await check(
        'packPractice',
        { ...result, drill: 3, drillPhase: 2, drillPoints: 6950, drillTicks: 1251, drillPackRank: 1 },
        true,
      );
      await tap('east');
      await check('packOriginal', { ...frame, reviewHidden: 0, review: 1, drill: 0 });
      await tap('east');
      await check('packResult', { ...result, review: 0 });
      // Release the tuck before the final run to the harbour. All
      // four opponents should pass before the flag. Keep the record.
      await play(1, { south: true });
      await rideTo(
        h,
        (i) => {
          if (i < 172) return route[i];
          const buttons = { ...route[i] };
          delete buttons.south;
          return buttons;
        },
        0,
        1260,
      );
      await check(
        'packOutpaced',
        { ...podium, mode: 5, phase: 3, ticks: 1259, packRank: 5, packTaken: 10 },
        true,
      );
    }
    await h.close();
    h = undefined;
    h = await load();
    assert.equal(h.loaded.saveRestored, true);
    await play(15);
    await check('packReload', { ...podium, ...wet, mode: 0, phase: 0 });
    await tap('east');
    await check('packSaved', { ...podium, ...wet, mode: 5, phase: 0 }, true);
    await play(1, { south: true });
    await play(204, { south: true });
    await check('packOff', { ...podium, mode: 5, phase: 4, ticks: 167, packRank: 5 }, true);
    await play(1);
    await tap('south');
    await check('packRetry', { ...podium, mode: 5, phase: 1, ticks: 1, packRank: 5, packTaken: 0 });
  } finally {
    await h?.close();
    if (existsSync(cart)) unlinkSync(cart);
    rmdirSync(scratch);
  }
}
