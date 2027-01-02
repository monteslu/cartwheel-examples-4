import assert from 'node:assert/strict';
import { constants, copyFileSync, existsSync, mkdirSync, mkdtempSync, rmdirSync, unlinkSync } from 'node:fs';
import { call, cartPath, openCart, ROOT } from './lib/romdev.mjs';
import { trace, rideTo, runMovie } from './foreshore-trace.mjs';

const dir = ROOT + '/out/gate/foreshore';
mkdirSync(dir, { recursive: true });
const args = process.argv.slice(2);
const hosts = args.filter((arg) => !arg.startsWith('--'));
const rain = trace('foreshore-squall');
const checkedLine = trace('foreshore-stance');
const slalom = trace('foreshore-slalom');
const pack = trace('foreshore-pack');
const lenses = new Set([63, 79, 108, 159, 182, 215, 254, 281, 299, 324, 363, 386]);
const wet = (i) => ({
  ...checkedLine[i],
  ...(lenses.has(i) ? { north: true } : {}),
  ...((i >= 46 && i < 59) ||
  (i >= 125 && i < 142) ||
  (i >= 239 && i < 252) ||
  (i >= 305 && i < 322) ||
  (i >= 394 && i < 406) ||
  (i >= 444 && i < 452)
    ? { r: true }
    : {}),
});
const bunch = (i) => ({
  ...pack[i],
  ...(i >= 96 && i < 103 ? { l: true } : {}),
  ...((i >= 21 && i < 26) || (i >= 109 && i < 123) || (i >= 180 && i < 200) ? { r: true } : {}),
});
const trial = (i) => ({
  ...(slalom[i] ?? { south: true }),
  ...(i >= 361 && i < 369 ? { l: true } : {}),
  ...(i >= 330 && i < 346 ? { r: true } : {}),
});
const won = { phase: 2, mode: 4, ticks: 2742, points: 6425, camera: 0, rainBest: 2742, rainWins: 1 };
for (const gpu of hosts.length ? hosts : ['gl', 'webgpu']) {
  const scratch = mkdtempSync(dir + '/motion-');
  const cart = scratch + '/foreshore.wasc';
  copyFileSync(cartPath('foreshore'), cart, constants.COPYFILE_FICLONE);
  const load = () =>
    openCart('foreshore', { gpu, seed: null, tag: 'foreshore-stance', load: { path: cart } });
  let h = await load();
  const play = async (frames, buttons = {}) => {
    await call('input', { op: 'set', ports: [buttons] }, h.session);
    await h.step(frames);
  };
  const tap = async (key) => {
    await play(1, { [key]: true });
    await play(1);
  };
  const check = async (name, expected = {}, capture = true) => {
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
      s.speed.toFixed(2),
      s.airBrake.toFixed(3),
      s.glance.toFixed(3),
      s.plant.toFixed(2),
      s.reviewTicks,
      s.drillTicks,
    );
    for (const [key, value] of Object.entries(expected)) assert.equal(s[key], value, name + ' ' + key);
    if (capture) await h.shot(dir + '/' + name + '-' + gpu + '.png');
    return s;
  };
  try {
    await play(15);
    await check('controls', { mode: 0, phase: 0 });
    if (args.includes('--pack')) {
      await tap('east');
      await play(1, { south: true });
      let t = 0;
      for (const tick of [
        20, 147, 581, 593, 610, 623, 670, 702, 729, 1080, 1098, 1138, 1150, 1179, 1199, 1226,
      ]) {
        t = await rideTo(h, bunch, t, tick);
        const s = await check('rearPack' + tick, { mode: 5, phase: 1, ticks: tick });
        if (tick === 593) assert(s.airBrake > 0.87);
        if (tick === 610) assert(s.airBrake < 0.01);
      }
      await rideTo(h, bunch, t, pack.length * 6);
      await check('rearWin', { mode: 5, phase: 2, packRank: 1, packWins: 1, ticks: 1252, points: 6950 });
      continue;
    }
    if (args.includes('--slalom')) {
      const next = async () => {
        await tap('left');
        await tap('left');
        await play(1, { south: true });
      };
      await next();
      let t = 0;
      for (const tick of [1950, 2024, 2052, 2160, 2190, 2210, 2230]) {
        t = await rideTo(h, trial, t, tick);
        await check('gateCheck' + tick, { mode: 3, phase: 1, ticks: tick });
      }
      await rideTo(h, trial, t, 2526);
      const best = { trialBest: 2520, hasGhost: 1, trialCount: 1 };
      await check('stanceSlalom', { ...best, phase: 2, mode: 3, ticks: 2520, points: 16000 });
      await h.close();
      h = undefined;
      h = await load();
      assert.equal(h.loaded.saveRestored, true);
      await play(15);
      await next();
      t = 0;
      for (const tick of [1960, 2032, 2150, 2200, 2249]) {
        t = await rideTo(h, (i) => slalom[i], t, tick);
        const s = await check(
          'ghostPose' + tick,
          { ...best, mode: 3, phase: 1, ticks: tick, airBrake: 0, glance: 0 },
          false,
        );
        if (tick === 2032) assert(s.ghostGlance > 0.95);
        if (tick === 2200) assert(s.ghostBrake > 0.95);
        if (tick === 2249) assert(s.ghostBrake < 0.05);
      }
      await rideTo(h, (i) => ({ ...slalom[i], r: true }), t, 2312);
      await check('ghostBehind', { mode: 3, phase: 1, ticks: 2312, ghostShown: 1 });
      await rideTo(h, (i) => slalom[i], 2312, 2333);
      await check('ghostHidden', { mode: 3, phase: 1, ticks: 2333, ghostShown: 0 }, false);
      continue;
    }
    if (args.includes('--film')) {
      await runMovie(
        h,
        dir + '/stance-' + gpu + '.mp4',
        [{ frames: 55 }, { frames: 1, north: true }, { frames: 83 }, { frames: 1, south: true }],
        checkedLine.length,
        158,
        wet,
      );
      await check('stanceFilm', won, false);
      continue;
    }
    await tap('north');
    await play(1, { south: true });
    let t = 0;
    if (args.includes('--duel')) {
      // With the unbraked race line, both skaters have one hand down
      // together. Glancing uphill must have no effect on the finish.
      for (const tick of [780, 800, 817, 840]) {
        t = await rideTo(h, (i) => (i >= 125 ? { ...rain[i], r: true } : rain[i]), t, tick);
        const s = await check('bothSlide' + tick, { mode: 4, phase: 1, ticks: tick });
        if (tick === 800) assert(Math.abs(s.plant) > 0.86 && s.glance > 0.97);
      }
      await rideTo(h, (i) => rain[i], t, rain.length * 6);
      await check('unbraked', { ...won, ticks: 2733, rainBest: 2733, points: 5450 }, false);
      continue;
    }
    for (const tick of [
      32, 296, 313, 342, 800, 817, 1032, 1340, 1368, 1496, 1848, 1908, 2419, 2665, 2671, 2676, 2693,
    ]) {
      t = await rideTo(h, wet, t, tick);
      const s = await check('rearWet' + tick, { mode: 4, phase: 1, ticks: tick });
      if ([313, 800, 1496].includes(tick)) assert(s.glance > 0.97);
      if ([1368, 1848].includes(tick)) assert(s.airBrake > 0.93);
    }
    await rideTo(h, wet, t, checkedLine.length * 6);
    const victory = await check('wetCheck', won);
    assert(victory.soleGap < 0.0003 && victory.handGap < 0.0005 && victory.rimGap < 0.002);
    await play(1, { west: true });
    await play(1848);
    await tap('south');
    const back = await check('controlReview', { ...won, reviewTicks: 1848, reviewPaused: 1 });
    assert(back.reviewBrake > 0.97 && back.reviewGlance > 0.91);
    await tap('left');
    await tap('right');
    await check(
      'controlSeek',
      {
        ...won,
        reviewTicks: 1848,
        reviewPaused: 1,
        reviewBrake: back.reviewBrake,
        reviewGlance: back.reviewGlance,
      },
      false,
    );
    await play(1, { down: true });
    await play(90);
    await check('controlFork', { ...won, drill: 2, drillTicks: 1848, drillBrake: back.reviewBrake }, false);
    await play(20, { south: true });
    const changed = await check('controlRelease', { ...won, drill: 2, drillTicks: 1868 }, false);
    assert(changed.drillBrake < 0.05);
    await tap('east');
    await tap('east');
    await tap('east');
    await tap('north');
    await tap('left');
    await play(1, { south: true });
    await play(119, { south: true });
    const fast = await check('cruiseSpeed', { mode: 2, phase: 1, ticks: 119 });
    await play(4, { l: true, south: true });
    await check('rising');
    await play(14, { l: true, south: true });
    const upright = await check('standing');
    await play(30, { l: true, r: true, south: true });
    const glance = await check('standingBack');
    await play(36, { l: true, r: true, south: true });
    const slow = await check('cruiseBrake');
    await play(26, { l: true, r: true, west: true, south: true, left: true });
    const wipe = await check('priority');
    await play(42, { south: true });
    const tucked = await check('crouch');
    assert(upright.airBrake > 0.88 && glance.glance > 0.98);
    assert(slow.speed < fast.speed);
    assert(wipe.airBrake < 0.001 && Math.abs(wipe.plant) > 0.81);
    assert(tucked.airBrake === 0 && tucked.glance < 0.002);
  } finally {
    await h?.close();
    if (existsSync(cart)) unlinkSync(cart);
    rmdirSync(scratch);
  }
}
