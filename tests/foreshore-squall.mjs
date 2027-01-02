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
import { race, trace, rideTo, runMovie } from './foreshore-trace.mjs';

const dir = ROOT + '/out/gate/foreshore';
mkdirSync(dir, { recursive: true });
const route = trace('foreshore-squall');
const camera = new Set([55, 90, 123, 187, 230, 269, 312, 346, 396]);
const input = (i) => (camera.has(i) ? { ...route[i], north: true } : route[i]);
const args = process.argv.slice(2);
const hosts = args.filter((arg) => !arg.startsWith('--'));
const first = args.includes('--first');
const film = args.includes('--film');
const previous = args.find((arg) => arg.startsWith('--from-cart='))?.slice('--from-cart='.length);
const won = {
  phase: 2,
  mode: 4,
  ticks: 2733,
  camera: 0,
  rainBest: 2733,
  rainWins: 1,
  rainScore: 5450,
  points: 5450,
  exits: 4,
  close: 4,
};
for (const gpu of hosts.length ? hosts : ['gl', 'webgpu']) {
  // Save data follows the path. Close between cartridges to exercise
  // the same save and reload behaviour as an upgrade on a real host.
  const scratch = mkdtempSync(dir + '/squall-');
  const path = scratch + '/foreshore.wasc';
  const filename = (name) => dir + '/' + name + '-' + gpu + '.png';
  const load = async (source) => {
    if (source) copyFileSync(source, path, constants.COPYFILE_FICLONE);
    return openCart('foreshore', { gpu, seed: null, tag: 'foreshore-squall', load: { path } });
  };
  let h;
  const play = async (frames, keys = {}) => {
    await call('input', { op: 'set', ports: [keys] }, h.session);
    await h.step(frames);
  };
  const tap = async (key) => {
    await play(1, { [key]: true });
    await play(1);
  };
  const check = async (name, expected = {}, capture = false) => {
    const s = await h.state();
    console.log(
      gpu,
      name,
      s['game.phase'],
      s['game.mode'],
      s['game.ticks'],
      s['game.camera'],
      s['game.rainBest'],
      s['game.droplets'],
    );
    for (const [key, value] of Object.entries(expected))
      assert.equal(s['game.' + key], value, name + ' ' + key);
    if (capture) await h.shot(filename(name));
    return s;
  };
  try {
    const dry = previous
      ? { best: 2714, wins: 1, hasGhost: 1, trialBest: 2483, trialCount: 1 }
      : { best: 0, wins: 0, hasGhost: 0, trialBest: 0, trialCount: 0 };
    if (previous) {
      h = await load(previous);
      await play(15);
      await play(1, { south: true });
      await rideTo(h, (i) => race[i], 0, race.length * 6);
      await check('oldOpen', { phase: 2, best: 2714, wins: 1 });
      await tap('east');
      await tap('left');
      await tap('left');
      await play(1, { south: true });
      const fast = trace('foreshore-slalom');
      await rideTo(h, (i) => fast[i], 0, fast.length * 6);
      await check('oldSlalom', { ...dry, phase: 2, mode: 3 });
      await h.close();
      h = undefined;
    }
    h = await load(cartPath('foreshore'));
    if (previous) assert.equal(h.loaded.saveRestored, true);
    await play(15);
    await check('dryOpen', { ...dry, mode: 0, phase: 0, rainBest: 0, rainWins: 0, rainScore: 0 });
    if (film) {
      const intro = [{ frames: 54 }, { frames: 1, north: true }, { frames: 97 }, { frames: 1, south: true }];
      await runMovie(h, dir + '/squall-' + gpu + '.mp4', intro, route.length, 152, input);
      await check('rainFilm', { ...won, ...dry });
      continue;
    }
    await play(1, { north: true });
    await play(8);
    await check('rain', { mode: 4, phase: 0, camera: 0 }, true);
    await tap('up');
    await check('noWetMatch', { mode: 4, phase: 0, heat: 0 });
    await play(1, { south: true });
    let t = 0;
    const measured = {};
    for (const tick of [
      13, 90, 273, 288, 348, 463, 573, 657, 800, 1000, 1008, 1550, 1764, 1921, 2180, 2591,
    ]) {
      t = await rideTo(h, input, t, tick);
      const s = await check('wet' + tick, { phase: 1, ticks: tick, mode: 4 }, true);
      assert(s['game.droplets'] > 35 && s['game.droplets'] < 9200);
      assert.equal(s['game.dust'], 0, 'Dry wheel dust in rain at tick ' + tick);
      if (tick === 800)
        for (const k of ['distance', 'x', 'points', 'rivalX', 'rivalSlide', 'rivalRolling'])
          measured['review' + k[0].toUpperCase() + k.slice(1)] = s['game.' + k];
      if (first && tick === 1008) break;
    }
    if (first) continue;
    await rideTo(h, input, t, route.length * 6);
    const victory = await check('wetFinish', { ...won, ...dry }, true);
    assert(victory['game.wheelGap'] < 0.0003);
    assert(victory['game.soleGap'] < 0.0003 && victory['game.soleShift'] > 0.001);
    assert(victory['game.handGap'] < 0.0005 && victory['game.rimGap'] < 0.002);
    assert(victory['game.deckRoll'] > 0.08);
    console.log(
      gpu,
      'wet tyre, sole, palm and rim gaps',
      ...['wheelGap', 'soleGap', 'handGap', 'rimGap', 'handAdjust', 'deckRoll'].map(
        (key) => victory['game.' + key],
      ),
    );
    await play(96);
    await check('wetSalute', { ...won, ...dry }, true);
    if (!previous) {
      // Seek back over a fully loaded hand slide. Every drop and each
      // reflection should be in the same place on a second viewing.
      await play(1, { west: true });
      await play(800);
      await play(1, { south: true });
      await play(1);
      const pose = {
        ...won,
        ...dry,
        ...measured,
        review: 1,
        reviewCamera: 3,
        reviewTicks: 800,
        reviewPaused: 1,
      };
      await check('wetRail', pose, true);
      await tap('left');
      await check('wetFrame', { reviewTicks: 799, reviewPaused: 1 });
      await tap('right');
      await check('wetReturn', pose, true);
      assert(
        readFileSync(filename('wetRail')).equals(readFileSync(filename('wetReturn'))),
        'paused rain changed on a reverse seek',
      );
      await tap('up');
      await check('wetPair', { ...pose, reviewHidden: 1 }, true);
      // Resume the same slide with the interface hidden. Follow both
      // axles through the side view and the transition back to grip.
      await play(1, { south: true });
      for (let t = 810; t <= 850; t += 10) {
        await play(10);
        await check(
          'wetPair' + t,
          { reviewCamera: 3, reviewHidden: 1, reviewTicks: t, reviewPaused: 0 },
          true,
        );
      }
      await play(1, { east: true });
      await play(1, { down: true });
      await play(90);
      await check('wetFork', { ...won, ...dry, drill: 2, drillTicks: 2493, drillMark: 2493 }, true);
      await rideTo(h, input, 2493, 2733);
      await check('wetPractice', {
        ...won,
        ...dry,
        drill: 3,
        drillPhase: 2,
        drillTicks: 2733,
        drillPoints: 5450,
      });
    }
    await h.close();
    h = undefined;
    h = await load();
    assert.equal(h.loaded.saveRestored, true);
    await play(15);
    const book = { ...dry, rainBest: 2733, rainWins: 1, rainScore: 5450 };
    await check('dryReload', { ...book, mode: 0, phase: 0 });
    await tap('north');
    await check('wetSaved', { ...book, mode: 4, phase: 0 }, true);
    await play(1, { south: true });
    await play(206, { right: true, south: true });
    await check('wetCrash', { ...book, mode: 4, phase: 4 }, true);
    // Holding tuck through an impact must leave the result up until
    // the player releases and presses the button a second time.
    await play(1);
    await tap('south');
    await check('wetRetry', { ...book, mode: 4, phase: 1, ticks: 1 });
    await tap('east');
    await tap('north');
    await check('dryAgain', { ...book, mode: 0, phase: 0, droplets: 0 });
    await play(1, { south: true });
    await rideTo(h, (i) => race[i], 0, 294);
    await check('backDry', { ...book, phase: 1, mode: 0, ticks: 294, droplets: 0 }, true);
  } finally {
    await h?.close();
    if (existsSync(path)) unlinkSync(path);
    rmdirSync(scratch);
  }
}
