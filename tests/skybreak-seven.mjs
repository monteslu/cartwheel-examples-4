// A full Crownline descent, with each input held exactly as on a pad.
// No jump picker, rewinds, checkpoints, save loads or teleports.
import assert from 'node:assert/strict';
import { mkdirSync } from 'node:fs';
import { call, openCart, ROOT } from './lib/romdev.mjs';
import { checkWorld } from './lib/skybreak-frame.mjs';
const route = [
  // hop, steer left, release left, release right, pull, let go, pump, apex, rollout, site
  [1602, 1556, 1657, 1702, 1615, 1661, 1685, 1670, 1745, 2],
  [4080, 4031, 4117, 4162, 4093, 4145, 4173, 4150, 4233, 3],
  [6340, 6288, 6401, 6401, 6353, 6414, 6450, 6403, 6510, 1],
  [7361, 7318, 7416, 7446, 7374, 7425, 7453, 7419, 7513, 4],
  [11552, 11512, 11613, 11658, 11565, 11618, 11647, 11616, 11707, 5],
  [12484, 12438, 12545, 12545, 12497, 12558, 12594, 12560, 12654, 6],
  [13082, 13039, 13137, 13167, 13095, 13143, 13168, 13131, 13228, 7],
];
const gpu = process.argv[2] || 'webgpu';
const has = s => process.argv.includes('--' + s);
const film = has('video'),
  finale = has('finale'),
  noon = has('midday'),
  tour = has('tour'),
  plain = has('clean');
// The WASI math library reaches the line a tick before the
// Linux build. Read each result five ticks after the rollout.
const last = 13431;
// Ride all seven, recording only the final 45 seconds. Start in Chase,
// go over the bars at Lower Bowl and land the last one in Shoulder.
const before = finale ? last + 156 - 45 * 60 : 0;
const base = ROOT + '/out/skybreak-seven/';
mkdirSync(base, { recursive: true });
const prefix =
  base +
  [noon ? 'day' : 'late', finale ? 'finale' : tour ? 'tour' : 'helmet', plain ? 'clean' : 'hud', gpu].join(
    '-',
  );
const cart = await openCart('skybreak', { gpu, seed: 42, tag: 'skybreak-seven' });
const play = async (n, pad = {}) => {
  await call('input', { op: 'set', ports: [pad] }, cart.session);
  await cart.step(n);
};
const tap = async k => {
  await play(3, { [k]: true });
  await play(3);
};
async function read() {
  return Object.fromEntries(
    Object.entries(await cart.state())
      .filter(([k]) => k.startsWith('game.'))
      .map(([k, v]) => [k.slice(5), v]),
  );
}
const snap = async name => {
  const file = prefix + '-' + name + '.png';
  await cart.shot(file);
  checkWorld(file);
};
function controls(t) {
  if (t > last) return {};
  const pad = { south: true };
  for (const [hop, left, right, inward, pull, release, pump] of route) {
    if (t >= left && t < right) pad.left = true;
    if (t >= right && t < inward) pad.right = true;
    if (t >= hop && t < hop + 3) pad.west = true;
    if (t >= pull && t < release) pad.up = true;
    if (t >= pump && t < pump + 3) pad.down = true;
  }
  if (
    finale
      ? [10700, 10760, 11902, 12722].includes(t)
      : tour &&
        [720, 1995, 2720, 3570, 4770, 5430, 6970, 7830, 8460, 9500, 10320, 11000, 12020, 12800].includes(t)
  )
    pad.r = true;
  return pad;
}
try {
  await play(18);
  for (const k of ['south', 'left', 'up', 'up']) await tap(k);
  if (finale) for (const key of ['west', 'up', 'west']) await tap(key);
  if (noon) {
    await tap('west');
    await tap('left');
  }
  const menu = await read();
  assert.equal(menu.route, 6);
  if (finale) assert.equal(menu.helmetFlips, 1);
  assert.equal(menu.sunset, +!noon);
  for (let i = 0; i < (3 - menu.camera) % 3; i++) await tap('r');
  if (!!menu.hidden !== plain) await tap('l');
  await play(1, { south: true });
  const start = await read();
  assert.equal(start.tick, 0);
  assert.equal(start.trail, 1);
  assert.equal(start.phase, 1);
  const shots = new Set([
    215,
    1120,
    3300,
    5030,
    5850,
    7100,
    8144,
    8830,
    9770,
    10530,
    11910,
    13410,
    last + 110,
  ]);
  for (const [hop, , , , , , , apex, save] of route) {
    for (const t of [hop - 9, apex, save - 46, save + 31]) shots.add(t);
  }
  if (finale) {
    for (const t of [
      before,
      11100,
      11545,
      11651,
      12164,
      12467,
      12529,
      12585,
      12849,
      13081,
      13117,
      13138,
      13168,
      13278,
    ])
      shots.add(t);
  }
  const script = [];
  let low = 1;
  for (let t = 1; t <= last + 156; t++) {
    const pad = controls(t);
    const i = route.findIndex(r => r[8] === t);
    if (
      t !== last + 156 &&
      t !== before &&
      (film || (!shots.has(t) && i < 0 && t !== last)) &&
      JSON.stringify(pad) === JSON.stringify(controls(t + 1))
    )
      continue;
    const frames = t + 1 - low;
    low = t + 1;
    if (film && t > before) {
      script.push({ frames, input: { ports: [pad] } });
      continue;
    }
    await play(frames, pad);
    if (t === before) {
      const lead = await read();
      assert.deepEqual([lead.tick, lead.phase, lead.camera, lead.flips, lead.gapRuns], [before, 1, 2, 4, 4]);
      console.log('lead in', lead.tick, lead.gapRuns, lead.camera);
    }
    if (film || t < before) continue;
    if (shots.has(t) || i >= 0 || t === last) {
      const s = await read();
      console.log(
        t,
        s.phase,
        s.tick,
        s.camera,
        s.gapSite,
        s.gapRuns,
        s.gapLast.toFixed(1),
        s.flips,
        s.trailPumps,
      );
      if (shots.has(t)) await snap(t);
      assert.equal(s.phase, t >= last ? 2 : 1);
      assert.equal(s.tick, Math.min(last, t));
      if (i >= 0) {
        assert.equal(s.gapRuns, i + 1);
        assert.equal(s.gapSite, route[i][9]);
      }
    }
  }
  if (film)
    await call(
      'frame',
      {
        op: 'video',
        video: { crf: 17, preset: 'fast', audioKbps: 224 },
        maxSeconds: 1650,
        steps: script,
        frames: last + 156 - before,
        path: prefix + '.mp4',
      },
      cart.session,
      { timeoutMs: 1710000 },
    );
  const end = await read();
  console.log('finish', end.tick, end.gapRuns, end.flips, end.trailPumps);
  assert.deepEqual([end.phase, end.tick, end.gapRuns, end.flips, end.trailPumps], [2, last, 7, 7, 7]);
  if (!film) {
    await tap('east');
    const result = await read();
    assert.equal(result.phase, 0);
    assert.equal(result.paint, 7);
    await snap('solar');
    await tap('west');
    await tap('r');
    assert.equal((await read()).paint, 0);
    await tap('r');
    assert.equal((await read()).paint, 7);
    await tap('west');
    await tap('north');
    assert.equal((await read()).paint, 0);
    await tap('north');
    assert.equal((await read()).paint, 7);
  }
} finally {
  await cart.close();
}
