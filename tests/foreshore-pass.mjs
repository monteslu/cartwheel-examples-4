import assert from 'node:assert/strict';
import {
  constants,
  copyFileSync,
  existsSync,
  mkdirSync,
  mkdtempSync,
  rmdirSync,
  unlinkSync,
  readFileSync,
} from 'node:fs';
import { call, cartPath, openCart, ROOT } from './lib/romdev.mjs';
import { trace, rideTo, runMovie } from './foreshore-trace.mjs';
const dir = ROOT + '/out/gate/foreshore';
mkdirSync(dir, { recursive: true });
const args = process.argv.slice(2);
const gallery = args.includes('--gallery'),
  rail = args.includes('--rail');
const previous = args.find((a) => a.startsWith('--from-cart='))?.slice('--from-cart='.length);
const film = args.includes('--film');
const hosts = args.filter((a) => !a.startsWith('--'));
const run = trace('foreshore-pass');
const cuts = new Set([44, 84, 114, 154, 178, 192, 230, 258, 288, 315, 333, 354]);
const ride = (i) => {
  const p = { ...run[i] };
  if (cuts.has(i)) p.north = true;
  if ((i >= 162 && i < 173) || (i >= 279 && i < 284)) p.r = true;
  return p;
};
const result = {
  phase: 2,
  mode: 6,
  ticks: 2228,
  passBest: 2228,
  passScore: 6200,
  passWins: 1,
  points: 6200,
  exits: 8,
};
for (const gpu of hosts.length ? hosts : ['gl', 'webgpu']) {
  const scratch = mkdtempSync(dir + '/pass-');
  const cart = scratch + '/foreshore.wasc';
  copyFileSync(previous ?? cartPath('foreshore'), cart, constants.COPYFILE_FICLONE);
  const load = () =>
    openCart('foreshore', { gpu, seed: null, tag: 'foreshore-kestrel', load: { path: cart } });
  let h = await load();
  const play = async (frames, buttons = {}) => {
    await call('input', { op: 'set', ports: [buttons] }, h.session);
    await h.step(frames);
  };
  const tap = async (key) => {
    await play(1, { [key]: true });
    await play(1);
  };
  const reload = async () => {
    await h.close();
    h = undefined;
    copyFileSync(cartPath('foreshore'), cart, constants.COPYFILE_FICLONE);
    h = await load();
    assert.equal(h.loaded.saveRestored, true);
    await play(15);
  };
  const check = async (name, want = {}, capture = true) => {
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
      s.camera,
      s.distance.toFixed(1),
      s.points,
      s.exits,
      s.passBest,
    );
    for (const [k, v] of Object.entries(want)) assert.equal(s[k], v, name + ' ' + k);
    if (capture) await h.shot(dir + '/' + name + '-' + gpu + '.png');
    return s;
  };
  try {
    await play(15);
    const legacy = previous
      ? { packWins: 1, packBest: 1251, packScore: 6950, savedRound: 1 }
      : { packWins: 0, packBest: 0, packScore: 0, savedRound: 0 };
    if (previous) {
      // Establish a standalone record and an in-progress Cup in the
      // previous game. Keep both intact when saving the Kestrel result.
      const pack = trace('foreshore-pack');
      await tap('east');
      await play(1, { south: true });
      await rideTo(h, (i) => pack[i], 0, 1251);
      await check('oldPack', { packBest: 1251, phase: 2 }, false);
      await tap('east');
      await tap('r');
      await play(1, { south: true });
      await rideTo(h, (i) => pack[i], 0, 1251);
      await play(12);
      await tap('south');
      await check('oldSeason', { ...legacy, cup: 1, firstCredit: 4, round: 1 }, false);
      await reload();
    }
    await check('kestrelHome', { ...legacy, mode: 0, phase: 0, passBest: 0 }, !rail);
    if (film) {
      // One recording through the win. Re-enter via West, hide the
      // timeline and use the half-speed control above the gorge.
      const reel = [
        { frames: 47 },
        { frames: 1, l: true },
        { frames: 77 },
        { frames: 1, south: true },
        ...run.map((_, i) => ({ frames: 6, ...ride(i) })),
        { frames: 137 },
        { frames: 1, west: true },
        { frames: 42 },
        { frames: 1, up: true },
        { frames: 784 },
        { frames: 1, west: true },
        { frames: 460 },
        { frames: 1, west: true },
        { frames: 1 },
        { frames: 1, west: true },
        { frames: 141 },
        { frames: 1, east: true },
      ];
      await runMovie(h, dir + '/pass-' + gpu + '.mp4', reel, 0, 82);
      await check('passFilm', { ...result, review: 0, reviewTicks: 2228 }, false);
      continue;
    }
    await tap('l');
    await check('kestrelTitle', { mode: 6, phase: 0 }, !rail);
    await tap('l');
    await check('kestrelToggle', { mode: 0, phase: 0 }, false);
    await tap('l');
    await play(20);
    await check('kestrelPreview', { mode: 6, phase: 0 }, gallery);
    if (args.includes('--first')) continue;
    await play(1, { south: true });
    await check('kestrelStart', { mode: 6, phase: 1, ticks: 0, distance: -860 }, !rail);
    let t = 0;
    const riding = [
      138, 322, 575, 666, 715, 758, 772, 779, 789, 848, 921, 958, 984, 1036, 1088, 1106, 1116, 1136, 1180,
      1264, 1370, 1496, 1602, 1692, 1874, 1958, 2046, 2173, 2228,
    ];
    const compare = new Map();
    for (const end of riding) {
      t = await rideTo(h, ride, t, end);
      const state = await check(
        'pass' + t,
        t === 2228 ? result : { mode: 6, phase: 1, ticks: t },
        gallery || (!rail && [322, 575, 715, 789, 848, 984, 1088, 1370, 1958].includes(t)),
      );
      compare.set(t, {
        reviewX: state.x,
        reviewDistance: state.distance,
        reviewPoints: state.points,
        reviewRivalX: state.rivalX,
        reviewRivalSlide: state.rivalSlide,
        reviewRivalRolling: state.rivalRolling,
      });
    }
    await play(126);
    const win = await check('kestrelWon', result, !rail);
    assert(win.passMargin > 2.06 && win.passMargin < 2.08, 'Expected 2.07 m at the first crossing');
    console.log('contact', win.wheelGap, win.handGap, win.soleGap, win.rimGap);
    assert(win.wheelGap < 0.001 && win.handGap < 0.0004 && win.soleGap < 0.0003 && win.rimGap < 0.002);
    if (rail || args.includes('--review')) {
      await play(1, { west: true });
      await check(
        'bridgeReview',
        { ...result, review: 1, reviewCamera: 3, reviewTicks: 0, reviewPaused: 0 },
        false,
      );
      await play(1, { up: true });
      let tick = 1;
      for (const mark of rail
        ? [
            138, 575, 715, 758, 789, 821, 848, 869, 890, 909, 921, 939, 958, 976, 984, 1001, 1018, 1036, 1058,
            1088, 1106, 1136, 1264, 1370, 1958, 2228,
          ]
        : [715, 848, 921, 958, 984, 1088, 1958, 2228]) {
        await play(mark - tick);
        tick = mark;
        await check(
          'gorge' + tick,
          {
            ...result,
            review: 1,
            reviewCamera: 3,
            reviewTicks: tick,
            reviewPaused: Number(tick === 2228),
            reviewHidden: 1,
            ...compare.get(tick),
          },
          rail || [848, 921, 958, 984].includes(tick),
        );
      }
      // Rewind a wooded corner and the open bridge. All foliage, its
      // shadows, passing clouds and the water must share the replay clock.
      await play(1, { south: true });
      await play(1, { up: true });
      const seekFrame = async (name, tick) => {
        const want = { ...result, reviewPaused: 1, reviewHidden: 0, reviewTicks: tick, ...compare.get(tick) };
        const file = (suffix) => readFileSync(dir + '/' + name + suffix + '-' + gpu + '.png');
        await tap('south');
        const frozen = await check(name + 'Pause', want);
        await tap('left');
        await check(name + 'Before', { ...result, reviewPaused: 1, reviewTicks: tick - 1 });
        assert(!file('Pause').equals(file('Before')), name + ' did not move back a frame');
        await tap('right');
        await check(name + 'Seek', want);
        assert(file('Pause').equals(file('Seek')), name + ' changed when stepping back and forward');
        return frozen;
      };
      await play(137);
      await seekFrame('pines', 138);
      await tap('south');
      await play(921 - 138 - 1);
      const still = await seekFrame('kestrel', 921);
      // Branch from the crosswind and check the air brake.
      await play(1, { down: true });
      await play(90);
      await check(
        'kestrelFork',
        { ...result, drill: 2, drillTicks: 921, drillX: still.reviewX, drillDistance: still.reviewDistance },
        false,
      );
      await play(19, { l: true });
      const fork = await check('kestrelBrake', { ...result, drill: 2, drillTicks: 940 }, true);
      assert(Math.abs(fork.drillBrake - (1 - 0.879 ** 19)) < 0.00001);
      await play(24, { south: true });
      const tucked = await check('kestrelRetuck', { ...result, drill: 2, drillTicks: 964 }, false);
      assert(tucked.drillBrake < 0.02);
      await tap('east');
      await tap('east');
      await check('kestrelReturn', { ...result, review: 0, drill: 0 }, false);
    }
    if (args.includes('--crash')) {
      await play(1, { south: true });
      await play(490, { south: true, right: true });
      const fall = await check('kestrelCrash', { mode: 6, phase: 4, passWins: 1, passBest: 2228 }, true);
      assert(fall.ticks < 490);
      await play(1);
      await play(1, { down: true });
      await play(90);
      await check(
        'kestrelRetry',
        { mode: 6, drill: 2, drillMark: Math.max(0, fall.ticks - 240), passWins: 1 },
        true,
      );
      await tap('east');
      await tap('east');
      await play(1, { south: true });
      await check('kestrelAgain', { mode: 6, phase: 1, distance: -860, ticks: 0, passWins: 1 }, false);
    }
    if (!rail) {
      await reload();
      await check(
        'kestrelRestore',
        { ...legacy, mode: 0, phase: 0, passWins: 1, passScore: 6200, passBest: 2228 },
        false,
      );
      if (previous) {
        await tap('r');
        await check('kestrelSeason', { ...legacy, round: 1, firstCredit: 4, cup: 1, passBest: 2228 }, false);
      }
    }
  } finally {
    await h?.close();
    if (existsSync(cart)) unlinkSync(cart);
    rmdirSync(scratch);
  }
}
