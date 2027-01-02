// The left rut of each of these seven takeoffs ends at a rock cut.
// Replay inputs from the jump picker. Check open air, a clean catch,
// the result camera and the separate records on the way back out.
import assert from 'node:assert/strict';
import { mkdirSync } from 'node:fs';
import { call, openCart, ROOT } from './lib/romdev.mjs';
import { checkWorld } from './lib/skybreak-frame.mjs';

const lines = [
  // spot, hop, apex, catch, steer before lip, hold past lip, steer in, decimetres
  [18, 232, 301, 361, 47, 48, 30, 90],
  [20, 307, 367, 401, 47, 12, 10, 101],
  [22, 242, 308, 359, 47, 48, 10, 125],
  [23, 297, 349, 395, 47, 16, 10, 153],
  [25, 262, 324, 377, 47, 44, 10, 231],
  [26, 197, 271, 320, 47, 52, 50, 234],
  [27, 317, 363, 416, 50, 20, 20, 198],
];
const gpu = process.argv[2] || 'webgpu';
const has = s => process.argv.includes('--' + s);
const spot = +(process.argv.find(x => x.startsWith('--spot='))?.slice(7) ?? 25);
const camera = has('chase') ? 2 : has('shoulder') ? 1 : 0;
const locked = has('ride-along');
assert.ok(!locked || camera === 0);
const lens = locked ? 'ride' : ['helmet', 'shoulder', 'chase'][camera];
const film = has('video'),
  survey = has('all'),
  plain = has('clean'),
  noon = has('midday');
assert.ok(lines.some(x => x[0] === spot) && !(film && survey));
const twice = has('double');
if (twice) assert.ok(!survey && [18, 22, 25, 26].includes(spot));
const dir = ROOT + '/out/skybreak-notches/';
mkdirSync(dir, { recursive: true });
const cart = await openCart('skybreak', { gpu, seed: 42, tag: 'skybreak-notches' });
const play = async (n, pad = {}) => {
  await call('input', { op: 'set', ports: [pad] }, cart.session);
  await cart.step(n);
};
const tap = async button => {
  await play(3, { [button]: true });
  await play(3);
};
async function read() {
  return Object.fromEntries(
    Object.entries(await cart.state())
      .filter(([k]) => k.startsWith('game.'))
      .map(([k, v]) => [k.slice(5), v]),
  );
}
async function run(i) {
  const [idx, hop, apex, land, before, left, right, best] = lines[i];
  const name =
    dir +
    (twice ? 'double-' : '') +
    (noon ? 'day-' : 'late-') +
    idx +
    '-' +
    lens +
    '-' +
    (plain ? 'clean-' : '');
  const snap = async label => {
    if (film) return;
    const file = name + label + '-' + gpu + '.png';
    await cart.shot(file);
    checkWorld(file);
  };
  const menu = await read();
  assert.equal(menu.spotChoice, idx);
  assert.equal(menu.guide, 2);
  assert.equal(menu.direct, 0);
  assert.equal(menu.bestGap, 0);
  if (!survey) await snap('select');
  const end = land + 42;
  const roll = hop + 12,
    release = roll + Math.round((land - roll) * (twice ? 0.735 : 0.55));
  const inverted = Math.round((roll + land) * 0.5);
  const frames = survey
    ? [hop - 5, hop + 18, inverted, apex, land - 4, land + 3]
    : [
        46,
        hop - 62,
        hop - 28,
        hop - 10,
        hop - 2,
        hop + 4,
        hop + 9,
        apex,
        land - 5,
        land + 5,
        end - 4,
        ...Array.from({ length: 13 }, (_, j) => Math.round(hop + ((j + 1) * (land - hop)) / 14)),
      ];
  const start = hop - 19,
    review = 2 * (end - start);
  const side = survey
    ? []
    : [
        end + 8,
        end + 2 * (hop - start) + 11,
        end + 2 * (apex - start),
        end + 2 * (land - start) - 13,
        end + review,
      ];
  const times = new Set([
    ...frames,
    ...side,
    ...(twice ? [roll + 12, roll + 15] : []),
    hop - before - 1,
    hop - 1,
    hop + 3,
    hop + left - 1,
    hop + left + right - 1,
    roll,
    release,
    land - 16,
    land + 1,
    end,
  ]);
  let now = 0,
    lowest = 1,
    widest = 0,
    record = 0;
  const script = [];
  await play(1, { south: true });
  for (const t of [...times].sort((a, b) => a - b)) {
    const pad = {};
    if (t <= end) pad.south = true;
    if (t >= hop - before && t < hop + left) pad.left = true;
    if (t >= hop + left && t < hop + left + right) pad.right = true;
    if (t >= hop && t < hop + 4) pad.west = true;
    if (t > roll && t <= release) pad.up = true;
    if (twice && t > roll + 12 && t <= roll + 15) pad.west = true;
    if (t > land - 16 && t <= land + 1) pad.down = true;
    if (film) script.push({ frames: t - now, input: { ports: [pad] } });
    else {
      await play(t - now, pad);
      const s = await read();
      if (!survey)
        console.log(
          idx,
          t,
          s.tick,
          s.phase,
          s.x.toFixed(2),
          s.gapOutside.toFixed(2),
          s.gapAir.toFixed(2),
          s.gapLast.toFixed(2),
          s.gapRuns,
          s.flip,
          s.jumpPeak,
          s.jumpResult,
          s.bestGap,
          s.jumpFilm,
        );
      if (frames.includes(t) || side.includes(t)) await snap(t);
      if (t < end) {
        assert.equal(s.phase, 1);
        assert.equal(s.tick, t);
        widest = Math.max(widest, s.gapOutside);
        lowest = Math.min(lowest, s.headVertical);
        if (t === land + 3 || t === hop - 5 || t === land + 5)
          assert.ok(s.headVertical > 0.22, 'camera points away from trail');
        if (t === inverted) console.log('vertical', idx, s.headVertical);
      }
      if (t === land + 1) {
        assert.equal(s.gapRuns, 0);
        assert.equal(s.gapPending, i + 1);
        assert.equal(s.gapRoll, 41);
        record = Math.round(10 * s.gapAir);
        assert.ok(Math.abs(record - best) <= 1);
        assert.ok(s.pumped > 0);
        assert.equal(s.bestGap, 0);
      }
    }
    now = t;
  }
  if (film)
    await call('frame', { op: 'video', steps: script, frames: now, path: name + gpu + '.mp4' }, cart.session);
  const result = await read();
  console.log('cliff', idx, result.jumpMedal, result.jumpBest, result.bestGap, widest.toFixed(2));
  assert.equal(result.jumpFilm, 1);
  assert.equal(result.jumpMedal, 4);
  assert.equal(result.jumpResult, 4);
  assert.ok(Math.abs(result.bestGap - best) <= 1);
  assert.equal(result.newGap, 1);
  if (twice) {
    assert.equal(result.jumpTrick, 4);
    assert.equal(result.bestTurns, 2);
    assert.equal(result.multiCount, 1);
  }
  if (film) return;
  assert.ok(widest > 0.3);
  if (locked) assert.ok(lowest < -0.24, 'camera did not invert');
  else assert.ok(lowest > 0, 'camera inverted without opt-in');
  assert.equal(result.bestGap, record);
  if (!survey) {
    assert.equal(result.replayRun, 0);
    await tap('north');
    assert.equal((await read()).replayRun, 1);
    await tap('south');
    const retry = await read();
    assert.equal(retry.gapRuns, 0);
    assert.equal(retry.bestGap, record);
    // Hold out too long. A crash must keep the earlier record.
    await play(120, { south: true, left: true });
    await play(82);
    assert.equal((await read()).phase, 4);
    await snap('fall');
  }
  await tap('west');
  assert.equal((await read()).bestGap, record);
  const solar = survey && i === lines.length - 1;
  assert.equal((await read()).paint, solar ? 7 : 0);
  await snap('result');
  await tap('north');
  assert.equal((await read()).bestGap, 0);
  assert.equal((await read()).paint, 0);
  await tap('north');
  assert.equal((await read()).paint, solar ? 7 : 0);
  assert.equal((await read()).bestGap, record);
}
try {
  await play(18);
  for (const k of ['south', 'left', 'up', 'up', 'west']) await tap(k);
  assert.equal((await read()).helmetFlips, 0);
  if (locked) {
    await tap('up');
    assert.equal((await read()).helmetFlips, 1);
    if (!film) await cart.shot(dir + 'guide-' + lens + '-' + gpu + '.png');
  }
  if (noon) {
    await tap('left');
    await tap('west');
  }
  await tap('north');
  const row = await read();
  assert.equal(row.route, 6);
  assert.equal(row.helmetFlips, +locked);
  assert.equal(row.spotChoice, 18);
  for (let n = 0; n < (camera + 3 - row.camera) % 3; n++) await tap('r');
  if (!!row.hidden !== plain) await tap('l');
  let cursor = 18;
  for (const [i, [k]] of lines.entries()) {
    if (!survey && k !== spot) continue;
    while (cursor < k) {
      await tap('right');
      cursor++;
    }
    await run(i);
  }
} finally {
  await cart.close();
}
