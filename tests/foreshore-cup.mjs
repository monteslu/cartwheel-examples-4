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
import { trace, race, rideTo, runMovie } from './foreshore-trace.mjs';

const dir = ROOT + '/out/gate/foreshore';
mkdirSync(dir, { recursive: true });
const args = process.argv.slice(2);
const hosts = args.filter((arg) => !arg.startsWith('--'));
const film = args.includes('--film');
const trial = args.includes('--slalom');
const wet = args.includes('--rain') || film;
const previous = args.find((arg) => arg.startsWith('--from-cart='))?.slice('--from-cart='.length);
const comeback = args.includes('--comeback');
const route = Number(trial) + 2 * Number(wet);
const record = ['cupPackOpen', 'cupSlalomOpen', 'cupPackSquall', 'cupSlalomSquall'][route];
const first = trial ? trace('foreshore-slalom') : trace('foreshore-pack');
const second = wet ? trace('foreshore-stance') : race;
const opening = (i) => {
  const buttons = { ...first[i] };
  if (trial && [22, 90, 175, 215, 280, 353].includes(i)) buttons.north = true;
  if (!trial && [32, 60, 93].includes(i)) buttons.north = true;
  if (!trial && ((i >= 108 && i < 122) || (i >= 179 && i < 200))) buttons.r = true;
  return buttons;
};
const duel = (i) => {
  const buttons = { ...second[i] };
  if ([63, 79, 108, 159, 182, 215, 254, 281, 299, 324, 363, 386].includes(i)) buttons.north = true;
  if (wet && ((i >= 125 && i < 142) || (i >= 305 && i < 322) || (i >= 444 && i < 452))) buttons.r = true;
  return buttons;
};
// The final has a different rolling grid for each point total.
const scores = readFileSync(ROOT + '/tests/foreshore-cup.inputs', 'utf8')
  .trim()
  .split('\n')
  .map((row) => {
    const [points, start, end, margin, keys] = row.trim().split(' ');
    return {
      points: +points,
      start: +start,
      end: +end,
      ticks: end - start,
      margin: +margin,
      controls(i) {
        const k = Number(keys[i]);
        assert(Number.isInteger(k) && k >= 0 && k <= 5);
        const b = { south: true };
        if (k >= 3) b.west = true;
        if (k % 3 !== 1) b[k % 3 ? 'right' : 'left'] = true;
        if ([14, 32, 48].includes(i)) b.north = true;
        return b;
      },
    };
  });
const chase = scores.find((line) => line.points === 8 + Number(trial) + Number(wet));
const clock = (tick) => Math.round(tick * (100 / 60));
const clean = {
  best: 0,
  packBest: 0,
  rainBest: previous ? 2733 : 0,
  trialBest: 0,
  trialCount: 0,
  hasGhost: 0,
};
const champion = {
  ...clean,
  cup: 3,
  round: 2,
  route,
  phase: 2,
  champion: 1,
  cupBest: 1,
  [record]: 1,
  ticks: chase.end,
  heat: 1,
  clockFace: clock(chase.ticks),
  savedRound: 0,
};
function recordTour() {
  const steps = [];
  const wait = (frames, input = {}) => steps.push({ frames, ...input });
  const press = (name, frames) => {
    wait(1, { [name]: true });
    wait(frames);
  };
  const roll = (controls, ticks) => {
    for (let f = 0; f < ticks; f += 6) wait(Math.min(ticks - f, 6), controls(f / 6));
  };
  wait(48);
  press('r', 104);
  if (trial) press('right', 90);
  wait(1, { south: true });
  roll(opening, trial ? 2483 : 1251);
  wait(112);
  press('south', 68);
  if (wet) press('right', 96);
  wait(1, { south: true });
  roll(duel, wet ? 2742 : 2714);
  wait(119);
  press('south', 106);
  press('south', 90);
  roll(chase.controls, chase.ticks);
  wait(109);
  press('west', 326);
  press('east', 96);
  return steps;
}

for (const gpu of hosts.length ? hosts : ['gl', 'webgpu']) {
  const scratch = mkdtempSync(dir + '/cup-');
  const cart = scratch + '/foreshore.wasc';
  copyFileSync(previous ?? cartPath('foreshore'), cart, constants.COPYFILE_FICLONE);
  const load = () => openCart('foreshore', { gpu, seed: null, tag: 'foreshore-cup', load: { path: cart } });
  let h = await load();
  const play = async (frames, buttons = {}) => {
    await call('input', { op: 'set', ports: [buttons] }, h.session);
    await h.step(frames);
  };
  const tap = async (name) => {
    await play(1, { [name]: true });
    await play(1);
  };
  const reload = async () => {
    await h.close();
    h = undefined;
    h = await load();
    assert.equal(h.loaded.saveRestored, true);
    await play(15);
  };
  const check = async (name, expected = {}, shot = false) => {
    const raw = await h.state();
    const s = Object.fromEntries(
      Object.entries(raw)
        .filter(([k]) => k.startsWith('game.'))
        .map(([k, v]) => [k.slice(5), v]),
    );
    console.log(
      gpu,
      name,
      s.cup,
      s.mode,
      s.phase,
      s.round,
      s.route,
      s.earned,
      s.firstCredit,
      s.secondCredit,
      s.ticks,
    );
    for (const [k, v] of Object.entries(expected)) assert.equal(s[k], v, name + ' ' + k);
    if (shot) await h.shot(dir + '/' + name + '-' + gpu + '.png');
    return s;
  };
  try {
    await play(15);
    if (previous) {
      const rain = trace('foreshore-squall');
      await tap('north');
      await play(1, { south: true });
      await rideTo(h, (i) => rain[i], 0, rain.length * 6);
      await check('oldSquall', { rainBest: 2733, rainWins: 1, rainScore: 5450, phase: 2 });
      await h.close();
      h = undefined;
      copyFileSync(cartPath('foreshore'), cart, constants.COPYFILE_FICLONE);
      h = await load();
      assert.equal(h.loaded.saveRestored, true);
      await play(15);
      await check('restoredSquall', { ...clean, rainWins: 1, rainScore: 5450, [record]: 0 });
    }
    await check('cupTitle', { ...clean, mode: 0, cup: 0, savedRound: 0 }, true);
    if (film) {
      await runMovie(h, dir + '/cup-' + gpu + '.mp4', recordTour(), 0);
      await check('cupFilm', { ...champion, finishCam: 0 });
      continue;
    }
    await tap('r');
    await check('gridPack', { cup: 1, route: 0, round: 0, mode: 5 }, true);
    await play(25, { right: true });
    await check('gridSlalom', { cup: 1, route: 1, round: 0, mode: 3 }, true);
    await play(1);
    if (!trial) await tap('left');
    if (args.includes('--first')) continue;
    if (args.includes('--retry')) {
      assert(!trial);
      await play(1, { south: true });
      await play(19, { south: true });
      await tap('east');
      await play(45);
      await check('cupLeave', { cupExit: 1, cup: 2, ticks: 19 }, true);
      await play(1, { south: true });
      await check('cupStay', { cupExit: 0, cup: 2, ticks: 19 });
      await play(420, { right: true, south: true });
      await check('cupCrash', { cup: 3, phase: 4, earned: 0, retryUsed: 0 }, true);
      await play(3);
      await play(1, { up: true });
      await check('cupSecondChance', { cup: 2, round: 0, ticks: 0, retryUsed: 1 });
      await play(360, { right: true, south: true });
      await tap('up');
      await check('cupRetrySpent', { cup: 3, phase: 4, retryUsed: 1 });
      await tap('south');
      await reload();
      await tap('r');
      await check('cupRetryRestored', { cup: 1, round: 1, retryUsed: 1, firstCredit: 0, mode: 0 });
      await play(1, { south: true });
      await play(420, { left: true, south: true });
      await play(1);
      await check('cupOut', { cup: 3, round: 1, phase: 4, earned: 0 }, true);
      await tap('south');
      await check('newCup', { cup: 1, retryUsed: 0, round: 0, mode: 5 });
      await play(1, { south: true });
      await tap('east');
      await tap('east');
      await check('quitCup', { cup: 0, phase: 0, mode: 0, savedRound: 0 });
      continue;
    }
    await play(1, { south: true });
    await check('startCup', { ...clean, cup: 2, phase: 1, round: 0, ticks: 0, mode: trial ? 3 : 5 });
    let t = await rideTo(h, opening, 0, trial ? 1636 : 1149);
    await check(trial ? 'cupGate' : 'cupPack', { cup: 2, phase: 1, ticks: t }, true);
    await rideTo(h, opening, t, trial ? 2483 : 1251);
    await play(75);
    const credit = trial ? 5 : 4;
    const stage = { ...clean, cup: 3, phase: 2, round: 0, earned: credit, savedRound: 0, retryUsed: 0 };
    await check('cupLine', stage, true);
    await tap('up');
    await check('cupMaximum', stage);
    await tap('down');
    await play(96);
    await check('cupPractice', { ...stage, drill: 2 }, true);
    await tap('east');
    await tap('east');
    await check('cupBack', { ...stage, drill: 0, review: 0 });
    await tap('south');
    const saved = { ...clean, cup: 1, savedRound: 1, round: 1, mode: 0, phase: 0, firstCredit: credit };
    await check('gridOpen', saved, true);
    if (wet) await tap('right');
    const secondMode = wet ? 4 : 0;
    await tap('east');
    await reload();
    await check('cupResume', { cup: 0, savedRound: 1 }, true);
    await tap('r');
    await check('cupCheckpoint', { ...saved, mode: secondMode, route });
    await check(wet ? 'gridRain' : 'gridDry', { ...saved, mode: secondMode, route }, true);
    await play(1, { south: true });
    await check('startDuel', { phase: 1, mode: secondMode, route, round: 1, ticks: 0, savedRound: 0 });
    t = await rideTo(h, duel, 0, wet ? 800 : 825);
    await check('cupCorner', { phase: 1, mode: secondMode, ticks: t }, true);
    t = await rideTo(h, duel, t, wet ? 2690 : 2662);
    await check('cupClock', { phase: 1, clockFace: clock(t) }, true);
    await rideTo(h, duel, t, wet ? 2742 : 2714);
    await play(74);
    await check(
      'cupDuel',
      { ...clean, phase: 2, cup: 3, earned: wet ? 5 : 4, round: 1, route, firstCredit: credit },
      true,
    );
    await tap('south');
    const final = {
      ...clean,
      phase: 0,
      cup: 1,
      savedRound: 2,
      round: 2,
      route,
      firstCredit: credit,
      secondCredit: wet ? 5 : 4,
    };
    await check('gridPursuit', final, true);
    await tap('right');
    await tap('left');
    await reload();
    await tap('r');
    await check('restorePursuit', final);
    if (comeback) {
      await play(1, { south: true });
      await play(590, { left: true, south: true });
      await play(1);
      const loss = await check(
        'cupFailedFinal',
        { ...clean, savedRound: 0, cup: 3, round: 2, champion: 0, [record]: 0, retryUsed: 0 },
        true,
      );
      assert(loss.phase > 2);
      await play(1, { south: true });
      await check('cupFinalRetry', {
        ...clean,
        cup: 2,
        retryUsed: 1,
        champion: 0,
        roll: 90,
        firstCredit: credit,
        secondCredit: wet ? 5 : 4,
      });
    } else {
      await play(1, { south: true });
    }
    await play(90, { left: true, west: true });
    const started = await check(
      'cupFinal',
      { phase: 1, cup: 2, round: 2, route, sector: 5, heat: 1, ticks: chase.start, roll: 0 },
      true,
    );
    assert(started.rival > started.distance + 4 && started.rival < started.distance + 12);
    t = await rideTo(h, chase.controls, 0, 166);
    await check('cupPass', { phase: 1, cup: 2, ticks: chase.start + t }, true);
    for (const [name, tick] of [
      ['cupBend', 311],
      ['cupFinish', 355],
      ['cupNear', 380],
      ['cupStripe', 398],
    ]) {
      t = await rideTo(h, chase.controls, t, tick);
      await check(name, { phase: 1, cup: 2, ticks: chase.start + t, clockFace: clock(t) }, true);
    }
    await rideTo(h, chase.controls, t, chase.ticks);
    await play(22);
    await check('cupRoll', champion, true);
    await play(63);
    const won = await check('cupWinner', { ...champion, retryUsed: Number(comeback) }, true);
    assert(Math.abs(won.margin - chase.margin) < 0.002);
    await tap('west');
    await play(214);
    const photo = { ...champion, finishCam: 1 };
    delete photo.clockFace;
    const motion = await check('cupPhoto', { ...photo, finishPaused: 0 }, true);
    assert.equal(motion.clockFace, clock(motion.finishTick - chase.start));
    await tap('south');
    await tap('up');
    await tap('north');
    const paused = await check('cupPause', { ...photo, finishPaused: 1, finishCamera: 0 }, true);
    await tap('left');
    await check('cupBackFrame', { finishTick: paused.finishTick - 1, finishPaused: 1 });
    await tap('right');
    await check(
      'cupRestore',
      { ...photo, finishPaused: 1, finishTick: paused.finishTick, clockFace: paused.clockFace },
      true,
    );
    const frame = (name) => readFileSync(dir + '/' + name + '-' + gpu + '.png');
    assert(frame('cupPause').equals(frame('cupRestore')), 'wind or timing changed on a reverse seek');
    await tap('south');
    await play(170);
    await check('cupAtLine', { ...champion, finishTick: chase.end, finishPaused: 1 }, true);
    await tap('east');
    await tap('up');
    await tap('east');
    await check('cupHome', { ...clean, cup: 0, phase: 0, [record]: 1, savedRound: 0 });
    await reload();
    await check('cupSaved', { ...clean, cup: 0, phase: 0, [record]: 1, savedRound: 0 });
  } finally {
    await h?.close();
    if (existsSync(cart)) unlinkSync(cart);
    rmdirSync(scratch);
  }
}
