// Jump trials use the controller only. The cart controls the score and
// switches to a fixed camera for the half-speed landing review.
import assert from 'node:assert/strict';
import { mkdirSync } from 'node:fs';
import { call, openCart, ROOT } from './lib/romdev.mjs';
import { readPng } from './lib/png.mjs';
import { checkWorld } from './lib/skybreak-frame.mjs';
const marks = [
  [0, 312, 399, 469, 510], // Sky Gate
  [1, 262, 329, 379, 159], // Long Lake
  [1, 252, 309, 354, 163], // The Cut
  [1, 237, 319, 381, 323], // Copper Falls
  [1, 262, 346, 407, 300], // Last Light
  [2, 252, 446, 548, 2101], // Saint Vertigo
  [2, 272, 400, 498, 962], // The Needle
  [2, 267, 385, 472, 760], // Cloud Bank
  [2, 277, 336, 385, 171], // River Bend
  [3, 297, 398, 470, 498], // High Tide
  [4, 222, 284, 331, 154], // East Wall
  [4, 207, 276, 330, 222], // Red Arch
  [4, 317, 433, 520, 781], // The Pulpit
  [4, 297, 401, 480, 656], // Sandstone
  [4, 247, 340, 411, 464], // The Chimney
  [5, 232, 342, 422, 601], // Ice Shelf
  [5, 242, 324, 385, 315], // Cold Front
  [5, 312, 381, 436, 232], // The Crevasse
  [6, 232, 300, 362, 615], // The Plunge
  [6, 317, 381, 433, 400], // Skyline
  [6, 307, 364, 405, 329], // Saddle
  [6, 212, 299, 360, 537], // High Pasture
  [6, 242, 304, 366, 539], // The Viaduct
  [6, 297, 346, 399, 362], // Headwall
  [6, 292, 368, 443, 613], // River Bend
  [6, 262, 325, 381, 373], // Low Water
  [6, 197, 268, 326, 514], // Lower Bowl
  [6, 317, 360, 419, 401], // The Finish
];
const gpu = process.argv[2] || 'gl';
const has = k => process.argv.includes('--' + k);
const spot = Number(process.argv.find(p => p.startsWith('--spot='))?.slice(7) ?? 18);
const survey = Number(process.argv.find(p => p.startsWith('--survey='))?.slice(9) ?? 0);
const film = has('video'),
  clean = has('clean'),
  tour = has('switch');
const crooked = has('cork');
const turns = has('triple') ? 3 : has('double') ? 2 : 1;
const invert = has('flip') || crooked || turns > 1;
const releaseMistake = has('early') ? -1 : has('late') ? -2 : 0;
assert.ok(!releaseMistake || invert);
const camera = has('chase') ? 2 : has('shoulder') ? 1 : 0;
const ride = has('ride-along');
assert.ok(!ride || (invert && camera === 0 && !tour && !survey));
const label = ride ? 'ride' : tour ? 'tour' : ['helmet', 'shoulder', 'chase'][camera];
const dir = ROOT + (invert ? '/out/skybreak-diamond/' : '/out/skybreak-bigair/');
mkdirSync(dir, { recursive: true });
const key =
  dir +
  (has('midday') ? 'noon-' : has('light') ? 'sun-' : '') +
  (turns === 3 ? 'triple-' : turns === 2 ? 'double-' : '') +
  (crooked ? 'off-' : invert ? 'flip-' : '') +
  (releaseMistake === -1 ? 'early-' : releaseMistake ? 'late-' : '') +
  spot +
  '-' +
  label +
  (clean ? '-clean-' : '-');
const cart = await openCart('skybreak', { gpu, seed: 42, tag: 'skybreak-bigair' });
const pedal = { south: true };
async function play(n, pad = {}) {
  if (!n) return;
  await call('input', { op: 'set', ports: [pad] }, cart.session);
  await cart.step(n);
}
async function tap(k) {
  await play(3, { [k]: true });
  await play(3);
}
async function read() {
  return Object.fromEntries(
    Object.entries(await cart.state())
      .filter(([k]) => k.startsWith('game.'))
      .map(([k, x]) => [k.slice(5), x]),
  );
}
async function snap(name) {
  const s = await read();
  console.log(
    name,
    s.tick,
    s.route,
    s.phase,
    s.guide,
    s.jumpId,
    s.jumpPeak,
    s.jumpFilm,
    s.jumpMedal,
    s.jumpBest,
    s.jumpResult,
    s.jumpNew,
    s.trailAir,
    s.pumped,
    s.lens,
    s.flip,
    s.spot,
    s.offAxis,
    s.jumpTrick,
    s.turns,
    s.bestTurns,
    s.multiCount,
  );
  if (!film) {
    const file = key + name + '-' + gpu + '.png';
    await cart.shot(file);
    if (name !== 'guide' && name !== 'lock') checkWorld(file);
    else {
      // The opaque guide covers the course. Check the actual prompt
      // in its bottom row, including the action glyph.
      const { w, h, rgb } = readPng(file);
      assert.deepEqual([w, h], [1920, 1080]);
      let ink = 0;
      for (let y = 866; y < 943; y++)
        for (let x = 880; x < 1630; x++) {
          const i = 3 * (y * w + x);
          if (rgb[i + 1] > 149 && rgb[i + 1] > rgb[i] + 37 && rgb[i + 2] > 151) ++ink;
        }
      assert.ok(ink > 620, 'No Big Air prompt in the riding guide');
      if (name === 'lock') {
        let mode = 0;
        for (let y = 198; y < 248; y++)
          for (let x = 1400; x < 1662; x++) {
            const i = 3 * (y * w + x);
            if (rgb[i + 1] > 147 && rgb[i + 1] > rgb[i] + 30 && rgb[i + 2] > 140) ++mode;
          }
        assert.ok(mode > 630, 'Missing ride-along setting');
      }
    }
  }
  return s;
}
// Stay in a single cart to catch camera occlusion, steering state leaking
// across mountains, and the first and last selectable jump on each route.
async function surveyLips() {
  assert.ok(survey > 0 && spot + survey <= marks.length && !film && !releaseMistake);
  for (let index = spot; index < spot + survey; index++) {
    if (index !== spot) await tap('right');
    const [k, hop, apex, land] = marks[index];
    const row = await read();
    assert.equal(row.route, k);
    assert.equal(row.jumpId, index + 1);
    assert.equal(row.guide, 2);
    const roll = hop + 12,
      release = roll + Math.round((land - roll) * 0.55);
    const lean = (index % 3) - 1;
    const frames = [roll + Math.round((land - roll) * 0.5), land - 24, land - 4, land + 8];
    let now = 0;
    await play(1, pedal);
    for (const t of [
      ...new Set([
        hop - 1,
        hop + 3,
        roll,
        roll + 5,
        release,
        apex,
        land - 16,
        land + 1,
        land + 42,
        ...frames,
      ]),
    ].sort((a, b) => a - b)) {
      const pad = { ...pedal };
      if (t >= hop && t <= hop + 3) pad.west = true;
      if (t > roll && t <= release) {
        pad.up = true;
        if (t <= roll + 5 && lean) pad[lean > 0 ? 'right' : 'left'] = true;
      }
      if (t > land - 16 && t <= land + 1) pad.down = true;
      await play(t - now, pad);
      now = t;
      if (frames.includes(t)) {
        const state = await read();
        assert.equal(state.tick, t);
        assert.equal(state.phase, 1);
        assert.equal(state.offAxis, lean);
        const file =
          dir + 'survey-' + String(index).padStart(2, '0') + '-' + frames.indexOf(t) + '-' + gpu + '.png';
        await cart.shot(file);
        checkWorld(file);
      }
    }
    const result = await read();
    assert.equal(result.jumpFilm, 1);
    assert.equal(result.jumpResult, 4);
    assert.equal(result.jumpMedal, 4);
    console.log('Diamond', index, result.jumpBest, 'lean', lean);
    await tap('west');
    assert.equal((await read()).guide, 2);
  }
}
async function run() {
  const [k, hop, apex, land, peak] = marks[spot];
  await play(18);
  await tap('south');
  const home = await read();
  const stepsToRoute = (k + 7 - home.route) % 7;
  for (let i = 0; i < Math.min(stepsToRoute, 7 - stepsToRoute); i++)
    await tap(stepsToRoute <= 3 ? 'right' : 'left');
  for (const b of ['up', 'up']) await tap(b);
  assert.equal((await snap('route')).mode, 5);
  await tap('west');
  assert.equal((await snap('guide')).guide, 1);
  if (has('light') || has('midday')) {
    assert.equal(k, 6, 'Time of day is on Crownline');
    assert.equal((await read()).sunset, 1);
    await tap('left');
    const noon = await snap('midday');
    assert.equal(noon.sunset, 0);
    assert.equal(noon.guide, 0);
    assert.equal(noon.route, k);
    if (!film) {
      // Check a patch of the 3D scene clear of both the menu and text.
      const image = name => readPng(key + name + '-' + gpu + '.png').rgb;
      const evening = image('route'),
        day = image('midday');
      let total = 0,
        delta = 0;
      for (let y = 32; y < 1040; y += 9)
        for (let x = 35; x < 950; x += 7) {
          let j = (y * 1920 + x) * 3;
          total++;
          if (
            Math.abs(evening[j] - day[j]) +
              Math.abs(evening[j + 1] - day[j + 1]) +
              Math.abs(evening[j + 2] - day[j + 2]) >
            26
          )
            delta++;
        }
      console.log('Changed scenery fraction', delta / total);
      assert.ok(delta / total > 0.16, 'Expected new light on the cliff and trail');
    }
    await tap('west');
    if (!has('midday')) {
      await tap('right');
      const dusk = await snap('evening');
      assert.equal(dusk.route, k);
      assert.equal(dusk.sunset, 1);
      assert.equal(dusk.guide, 0);
      await tap('west');
    }
  }
  if (ride) {
    assert.equal(k, 6);
    assert.equal((await read()).helmetFlips, 0);
    await tap('up');
    assert.equal((await snap('lock')).helmetFlips, 1);
  }
  await tap('north');
  const begin = await read();
  assert.equal(begin.guide, 2);
  assert.equal(begin.route, k);
  assert.equal(
    begin.spotChoice,
    marks.findIndex(a => a[0] === k),
  );
  for (let j = begin.spotChoice; j < spot; j++) await tap('right');
  for (let j = 0; j < (camera + 3 - begin.camera) % 3; ++j) await tap('r');
  if (!!begin.hidden !== clean) await tap('l');
  const menu = await snap('board');
  assert.equal(menu.camera, camera);
  assert.equal(menu.spotChoice, spot);
  if (survey) return surveyLips();
  if (has('menu')) {
    for (let n = 0; n < 7; n++) {
      await tap('down');
      const sample = await snap('summit' + n);
      assert.equal(sample.route, (k + n + 1) % 7);
      assert.equal(
        sample.spotChoice,
        marks.findIndex(a => a[0] === sample.route),
      );
    }
    for (let j = marks.findIndex(a => a[0] === k); j < spot; j++) await tap('right');
  }
  const end = land + 42;
  const script = [];
  let now = 0;
  await play(1, pedal);
  if (!film) assert.equal((await snap('start')).tick, 0);
  const times = [
    24,
    73,
    124,
    hop - 53,
    hop - 27,
    hop - 14,
    hop - 7,
    hop - 1,
    hop + 3,
    hop + 9,
    hop + 19,
    ...Array.from({ length: 13 }, (_, i) => Math.round(hop + ((land - hop) * (i + 1)) / 14)),
    apex,
    apex - 7,
    apex + 14,
    land - 31,
    land - 16,
    land - 15,
    land - 6,
    land - 1,
    land,
    land + 1,
    land + 15,
    land + 39,
    end,
  ];
  const roll = hop + 12,
    period = land - roll;
  const release =
    roll +
    Math.round(period * (releaseMistake === -1 ? 0.21 : releaseMistake ? 0.94 : turns > 1 ? 0.735 : 0.55));
  if (invert)
    times.push(
      roll,
      roll + 1,
      roll + 6,
      roll + Math.round(period * 0.24),
      roll + Math.round(period * 0.43),
      roll + Math.round(period * 0.5),
      release,
      release + 1,
    );
  if (turns > 1) {
    // The second edge comes 12 ticks into the pull. The third comes
    // 15 ticks later. Always include the neutral frame between taps.
    times.push(roll + 12, roll + 15);
    if (turns === 3) times.push(roll + 27, roll + 30);
    for (let j = 1; j < turns * 12; j++) times.push(roll + Math.round((period * j) / (turns * 12)));
  }
  let inversions = 0,
    upright = true;
  const playTo = async (t, pad, name = t) => {
    if (film) script.push({ frames: t - now, input: { ports: [pad] } });
    else {
      await play(t - now, pad);
      if (name !== null) return await snap(name);
    }
  };
  for (const t of [...new Set(times)].sort((a, b) => a - b)) {
    const pad = { ...pedal };
    if (t >= hop && t <= hop + 3) pad.west = true;
    if (invert && t > roll && t <= release) {
      pad.up = true;
      if (crooked && t <= roll + 6) pad.left = true;
    }
    if (t > land - 16 && t <= land + 1) pad.down = true;
    if (tour && (t === hop - 53 || t === hop + 19)) pad.r = true;
    if ((turns > 1 && t > roll + 12 && t <= roll + 15) || (turns === 3 && t > roll + 27 && t <= roll + 30))
      pad.west = true;
    const s = await playTo(t, pad);
    now = t;
    if (film || t === end) continue;
    assert.equal(s.phase, 1);
    assert.equal(s.jumpId, spot + 1);
    assert.equal(s.tick, t);
    if (t === apex) assert.ok(Math.abs(s.jumpPeak - peak) <= 4);
    if (invert && t === roll + 1) {
      assert.equal(s.flip, period);
      assert.equal(s.offAxis, crooked ? -1 : 0);
      assert.equal(s.flipStart, roll);
    }
    if (turns > 1 && t === roll + 15) assert.deepEqual([s.turns, s.second], [2, 12]);
    if (turns === 3 && t === roll + 30) assert.deepEqual([s.turns, s.third], [3, 27]);
    if (turns > 1 && ride && t > roll && t < land) {
      if (s.headVertical < -0.36 && upright) {
        inversions++;
        upright = false;
      } else if (s.headVertical > 0.31) upright = true;
    }
    if (turns === 1 && ride && !crooked && !releaseMistake && t === roll + Math.round(period * 0.5)) {
      assert.ok(s.headVertical < -0.55, 'camera must be upside down');
      assert.equal(s.camera, 0);
    }
    if (invert && t === release + 1) assert.equal(s.spot, releaseMistake || 1);
    if (t === land) {
      assert.equal(s.flip, 0);
      assert.equal(s.flips, invert && !releaseMistake ? turns : 0);
      if (turns > 1 && ride) assert.equal(inversions, turns);
      if (releaseMistake) assert.equal(s.pumped, 0);
      else assert.ok(s.pumped > 0);
    }
  }
  const start = Math.max(hop - 19, end - 361);
  const length = 2 * (end - start);
  for (const d of [
    6,
    32,
    2 * (apex - start) - 52,
    2 * (apex - start) - 14,
    2 * (apex - start),
    2 * (apex - start) + 23,
    2 * (land - start) - 38,
    2 * (land - start),
    length - 23,
    length,
  ]) {
    if (end + d <= now) continue;
    await playTo(end + d, {}, 'side' + d);
    now = end + d;
  }
  if (film)
    await call('frame', { op: 'video', steps: script, frames: now, path: key + gpu + '.mp4' }, cart.session);
  const result = await snap('end');
  assert.equal(result.jumpFilm, 1);
  assert.equal(result.lens, 2);
  const target = releaseMistake ? 0 : invert ? 4 : 3;
  assert.equal(result.jumpResult, target);
  if (!releaseMistake) assert.ok(result.jumpBest >= peak - 4);
  assert.equal(result.jumpMedal, target);
  if (invert) assert.equal(result.jumpTrick, releaseMistake || turns * 2 - (crooked ? 0 : 1));
  if (turns > 1) {
    assert.equal(result.bestTurns, releaseMistake ? 0 : turns);
    assert.equal(result.multiCount, releaseMistake ? 0 : 1);
  }
  assert.equal(result.replayRun, 0);
  if (!film) {
    await tap('north');
    const repeat = await snap('repeat');
    assert.equal(repeat.jumpFilm, 1);
    assert.equal(repeat.replayRun, 1);
    assert.ok(repeat.tick < result.tick);
    await tap('south');
    const fresh = await snap('again');
    assert.equal(fresh.jumpFilm, 0);
    assert.equal(fresh.tick, 5);
    assert.equal(fresh.jumpPeak, 0);
    assert.equal(fresh.jumpId, spot + 1);
    assert.equal(fresh.jumpMedal, target);
    assert.equal(fresh.flip, 0);
    assert.equal(fresh.bestTurns, result.bestTurns);
    assert.equal(fresh.turns, 0);
    assert.equal(fresh.offAxis, 0);
    if (has('falls')) {
      await play(122, { south: true, left: true });
      await play(3);
      const crash = await snap('fall');
      assert.equal(crash.phase, 4);
      assert.equal(crash.jumpFilm, 0);
      await tap('south');
      const restarted = await snap('recovered');
      assert.equal(restarted.phase, 1);
      assert.equal(restarted.tick, 5);
      assert.equal(restarted.jumpPeak, 0);
      assert.equal(restarted.jumpBest, fresh.jumpBest);
      await play(122, { south: true, left: true });
      await tap('west');
      const choose = await snap('choose');
      assert.equal(choose.guide, 2);
      assert.equal(choose.spotChoice, spot);
    }
    await tap('east');
    const normal = await snap('back');
    assert.equal(normal.phase, 0);
    assert.equal(normal.jumpId, 0);
    assert.equal(normal.practice, 0);
  }
}
try {
  await run();
} finally {
  await cart.close();
}
