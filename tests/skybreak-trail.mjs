// Full descent or a shorter run over Crownline's first crest. Keep the
// controller events identical for video, inspection and both backends.
import assert from 'node:assert/strict';
import { mkdirSync, copyFileSync, mkdtempSync, rmSync } from 'node:fs';
import { openCart, ROOT, call, cartPath } from './lib/romdev.mjs';
import { checkWorld } from './lib/skybreak-frame.mjs';

const gpu = process.argv[2] || 'gl';
const flag = k => process.argv.includes('--' + k);
const camera = flag('chase') ? 2 : flag('shoulder') ? 1 : 0;
const root = ROOT + '/out/gate/skybreak/';
mkdirSync(root, { recursive: true });
const section = [
  'chain',
  'meadow',
  'crossing',
  'double',
  'headwall',
  'river',
  'shelves',
  'walls',
  'grove',
  'station',
  'plunge',
].find(flag);
const rideName = section || ['whip', 'skid', 'tour', 'hop', 'quays'].find(flag);
const key = 'trail-' + (rideName ? rideName + '-' : '') + ['helmet', 'shoulder', 'chase'][camera] + '-';
const upgrade = flag('upgrade');
const full = flag('finish') || upgrade;
const cartridge = cartPath('skybreak');
let cart;
const play = async (n, buttons = {}) => {
  await call('input', { op: 'set', ports: [buttons] }, cart.session);
  await cart.step(n);
};
async function tap(button) {
  await play(3, { [button]: true });
  await play(3);
}
async function shot(name) {
  const path = root + key + name + '-' + gpu + '.png';
  await cart.shot(path);
  if (name !== 'guide') checkWorld(path);
  const r = await cart.state();
  const s = Object.fromEntries(
    Object.keys(r)
      .filter(k => k.startsWith('game.'))
      .map(k => [k.slice(5), r[k]]),
  );
  console.log(
    name,
    ...[
      'mode',
      'trail',
      'phase',
      'tick',
      'distance',
      'velocity',
      'rival',
      'guideHeight',
      'trailAir',
      'trailJumps',
      'trailPumps',
      'crownTrail',
    ].map(k => Math.round(100 * s[k]) / 100),
  );
  return s;
}
async function main() {
  await play(15);
  await tap('south');
  await tap('left');
  await tap('up');
  await tap('up');
  for (let j = 0; j < camera; j++) await tap('r');
  if (flag('clean') || (flag('video') && !flag('hud'))) await tap('l');
  const menu = await shot('menu');
  assert.equal(menu.mode, 5);
  assert.equal(menu.route, 6);
  assert.equal(menu.trail, 1);
  assert.equal(menu.camera, camera);
  if (!flag('clean') && !flag('video')) {
    await tap('west');
    assert.equal((await shot('guide')).guide, 1);
    await tap('east');
  }
  const steps = [];
  const pedal = { south: true };
  if (flag('look')) {
    await play(475, pedal);
    await play(234, { north: true });
    const stop = await shot('stop');
    assert.equal(stop.velocity, 0);
    for (let id = 0; id < 3; id++) {
      for (const [name, rx, ry] of [
        ['valley', -1, 0.12],
        ['down', -0.74, 0.57],
        ['up', 0, -0.93],
        ['bank', 1, 0],
      ]) {
        await play(31, { north: true, axes: { rx, ry } });
        const glance = await shot(name + id);
        assert.equal(glance.distance, stop.distance);
        assert.equal(glance.camera, id);
        assert.equal(glance.x, stop.x);
        assert.ok(Math.abs(glance.lookX - rx) < 0.15 && Math.abs(glance.lookY - ry) < 0.15);
      }
      await play(61, { north: true });
      const front = await shot('centre' + id);
      assert.equal(front.lookX, 0);
      assert.equal(front.lookY, 0);
      await play(3, { north: true, r: true });
      await play(3, { north: true });
    }
    await play(120, pedal);
    const riding = await shot('restart');
    assert.ok(riding.velocity > 1 && riding.distance > stop.distance);
    assert.equal(riding.phase, 1);
    return;
  }
  const windows = {
    chain: [945],
    plunge: [4700],
    grove: [2680],
    crossing: [
      2190, 2275, 2315, 2359, 2382, 2399, 2407, 2414, 2419, 2426, 2431, 2439, 2445, 2450, 2456, 2461, 2471,
      2482, 2491, 2504, 2518, 2550, 2588, 2651, 2716, 2748, 2763, 2780, 2794, 2810, 2852, 2910, 2980,
    ],
    meadow: [
      910, 977, 1070, 1105, 1126, 1148, 1161, 1173, 1185, 1196, 1208, 1220, 1233, 1246, 1260, 1301, 1348,
      1365, 1383, 1396, 1436, 1490, 1550, 1580, 1605, 1629, 1641, 1655, 1668, 1681, 1689, 1720, 1770, 1810,
    ],
    walls: [
      0, 173, 395, 481, 757, 878, 899, 973, 1126, 1196, 1259, 1424, 1642, 2132, 2450, 2780, 3264, 3510, 4050,
      4193, 4444, 4632, 4803, 5052, 5103, 5200, 5412, 5805, 6186, 6252, 6269, 6288,
    ],
    station: [
      3780, 3820, 3900, 3990, 4010, 4027, 4038, 4046, 4055, 4062, 4069, 4076, 4084, 4096, 4120, 4150, 4193,
      4250, 4290, 4340, 4400, 4444, 4495, 4540, 4570, 4612, 4650, 4680,
    ],
    double: [
      5620, 5750, 5808, 5836, 5910, 6032, 6090, 6156, 6175, 6196, 6210, 6224, 6239, 6252, 6266, 6279, 6290,
      6302, 6318, 6352, 6370, 6440, 6512, 6580,
    ],
    headwall: [
      6630, 6720, 6800, 6971, 7003, 7027, 7051, 7110, 7190, 7230, 7246, 7257, 7279, 7304, 7319, 7388, 7484,
      7580,
    ],
    river: [
      8760, 8820, 8940, 9020, 9060, 9076, 9093, 9115, 9137, 9154, 9166, 9228, 9298, 9335, 9363, 9388, 9402,
      9420, 9442, 9460, 9500, 9590, 9700,
    ],
    shelves: [
      950, 1195, 1373, 1642, 2132, 2450, 2780, 3264, 3510, 4050, 4193, 4444, 4632, 4803, 5200, 5412, 5805,
      6176, 6269, 6721, 7037, 7290, 7700, 8199, 8503, 8833, 9112, 9393, 10023, 10355, 10724, 10900, 11080,
      11452, 11895, 12043, 12397, 12580, 12975, 13150,
    ],
  };
  let at = -1;
  if (section) {
    at = windows[section][0];
    await play(at + 1, pedal);
  }
  const start = at;
  const stateAt = async (to, buttons = pedal) => {
    const frames = to - at;
    at = to;
    if (flag('video')) {
      steps.push({ frames, input: { ports: [buttons] } });
      return;
    }
    await play(frames, buttons);
    const s = await shot(to);
    assert.equal(s.phase, 1);
    assert.equal(s.tick, to);
    assert.equal(s.trail, 1);
    assert.equal(s.gates, 0);
    assert.equal(s.ghostActive, 0);
    return s;
  };
  if (section === 'chain') {
    // Three jumps. Work the first and third sideways, pump all three.
    const swing = { south: true, north: true, right: true };
    const load = { south: true, down: true };
    for (const t of [1071, 1136, 1155, 1172]) await stateAt(t);
    for (const t of [1189, 1203]) await stateAt(t, swing);
    await stateAt(1230);
    await stateAt(1234, load);
    const first = await stateAt(1254);
    await stateAt(1384);
    await stateAt(1387, load);
    const second = await stateAt(1406);
    await stateAt(1613);
    await stateAt(1635, swing);
    await stateAt(1654);
    await stateAt(1657, load);
    const third = await stateAt(1687);
    await stateAt(1770);
    if (first) {
      assert.equal(first.streak, 1);
      assert.equal(second.streak, 2);
      assert.equal(third.streak, 3);
      assert.equal(third.trailPumps, 3);
      assert.equal(third.whips, 2);
    }
  }
  // Longer checks use the same start line.
  if (full) {
    for (const t of [
      75, 470, 857, 1175, 1977, 2796, 4006, 5026, 6772, 7363, 8799, 10341, 11259, 12627, 13150,
    ])
      if (t > at) await stateAt(t);
    await play(13400 - at, pedal);
    const end = await shot('finish');
    assert.equal(end.phase, 2);
    assert.ok(end.tick > 13150 && end.tick < 13400);
    if (section === 'chain') {
      assert.equal(end.streak, 0);
      assert.equal(end.newStreak, 1);
      assert.equal(end.trailBest, 3);
    }
    assert.ok(end.trailJumps >= 25 && end.lastJump > 15);
    assert.equal(end.crownTrail, end.tick);
    assert.equal(end.crownBest, menu.crownBest);
    await tap('east');
    const select = await shot('best');
    assert.equal(select.crownTrail, end.tick);
    assert.equal(select.phase, 0);
    await tap('down');
    await tap('down');
    const normal = await shot('race');
    assert.equal(normal.trail, 0);
    assert.equal(normal.mode, 0);
    await play(268, pedal);
    const fall = await shot('washout');
    assert.equal(fall.phase, 4);
    assert.equal(fall.missed, 1);
    assert.equal(fall.crownTrail, end.tick);
    return end.tick;
  }
  if (flag('recovery')) {
    await stateAt(67, { south: true, right: true });
    await stateAt(332);
    await play(148, { south: true, left: true });
    const drop = await shot('slip');
    assert.equal(drop.phase, 4);
    assert.equal(drop.missed, 0);
    assert.ok(drop.approach > 0);
    await tap('down');
    const retry = await shot('retry');
    assert.equal(retry.tick, drop.approach);
    assert.equal(retry.waiting, 1);
    assert.equal(retry.practice, 1);
    await play(259, pedal);
    const resumed = await shot('resumed');
    assert.ok(resumed.tick > drop.tick);
    assert.equal(resumed.phase, 1);
    assert.equal(resumed.trail, 1);
    return;
  }
  if (section === 'grove') {
    // Swing right at the trees, look across the grove from the shelf,
    // then flick left on the next crest. Pump all three landings.
    const load = { ...pedal, down: true };
    const whip = { ...pedal, north: true };
    for (const t of [2711, 2731, 2747, 2754]) await stateAt(t);
    await stateAt(2773, { ...whip, right: true });
    await stateAt(2790);
    await stateAt(2802, load);
    const first = await stateAt(2820);
    for (const t of [2855, 2880, 2914]) await stateAt(t);
    const glance = camera === 0 ? { ...pedal, axes: { rx: -0.246, ry: 0.139 } } : pedal;
    for (const t of [2939, 2960, 2997, 3020]) await stateAt(t, glance);
    for (const t of [3045, 3069, 3105, 3136, 3170, 3192, 3206, 3222]) await stateAt(t);
    await stateAt(3241, { ...whip, left: true });
    await stateAt(3258);
    await stateAt(3265, load);
    const second = await stateAt(3280);
    for (const t of [3302, 3344, 3391, 3433, 3450, 3474, 3500, 3518]) await stateAt(t);
    await stateAt(3526, load);
    const third = await stateAt(3543);
    await stateAt(3580);
    if (third) {
      assert.equal(first.whips, 1);
      assert.equal(second.whips, 2);
      assert.equal(third.streak, 3);
      assert.equal(third.trailPumps, 3);
    }
  } else if (section === 'plunge') {
    // Jump on the lip above the station, whip, catch and pump.
    // A second hop on the steepening face and a third above the
    // railway link the whole descent into a single streak.
    const load = { south: true, down: true };
    const pop = { south: true, west: true };
    const swing = { south: true, north: true, left: true };
    await stateAt(4750);
    await stateAt(4790, load);
    const guide = [await stateAt(4810, load)];
    await stateAt(4836, load);
    await stateAt(4840, pop);
    await stateAt(4857, swing);
    await stateAt(4877);
    const first = await stateAt(4902, load);
    await stateAt(4940, load);
    guide.push(await stateAt(4967, load));
    await stateAt(4970, pop);
    await stateAt(4987);
    await stateAt(5004);
    const second = await stateAt(5026, load);
    const glance = camera === 0 ? { ...load, axes: { rx: -0.19, ry: 0.19 } } : load;
    for (const t of [5045, 5062, 5082, 5100, 5127]) await stateAt(t, glance);
    for (const t of [5150, 5180, 5204]) await stateAt(t, load);
    guide.push(await stateAt(5221, load));
    await stateAt(5224, pop);
    await stateAt(5235);
    await stateAt(5247);
    const third = await stateAt(5263, load);
    for (const t of [5286, 5325, 5360, 5395, 5428, 5470, 5515, 5564, 5600]) await stateAt(t, load);
    if (first) {
      for (const cue of guide) {
        assert.ok(cue.rival > cue.distance + 1 && cue.guideHeight > 0.56);
        assert.equal(cue.trailAir, 0);
      }
      assert.equal(first.whips, 1);
      assert.equal(first.streak, 1);
      assert.equal(second.streak, 2);
      assert.equal(third.streak, 3);
      assert.ok(third.velocity > 25);
    }
  } else if (section && section !== 'chain') {
    let jumps = 0;
    for (const t of windows[section].slice(1)) {
      const pose = await stateAt(t);
      if (!pose) continue;
      assert.ok(pose.rival > pose.distance && pose.velocity > 2 && pose.velocity < 28);
      if (pose.trailAir > 0) jumps++;
    }
    if (!flag('video')) assert.ok(jumps > 2);
  } else if (flag('quays')) {
    // The river should remain registered to its bridges as the rider
    // goes over the lip and turns to look past the left grip.
    for (const t of [173, 282, 366, 438, 446]) await stateAt(t);
    await stateAt(449, { south: true, west: true });
    for (const t of [466, 480, 494, 516, 531]) await stateAt(t);
    await stateAt(535, { south: true, down: true });
    await stateAt(560);
    const pan = (t, rx, ry) => stateAt(t, { south: true, axes: { rx, ry } });
    await pan(591, -0.21, 0.11);
    await pan(620, -0.43, 0.31);
    const bend = await pan(665, -0.56, 0.56);
    await pan(697, -0.62, 0.68);
    await pan(735, -0.49, 0.58);
    await pan(771, -0.35, 0.32);
    await pan(809, -0.17, 0.17);
    await stateAt(859);
    const exit = await stateAt(919);
    if (exit) {
      assert.ok(bend.lookX < -0.38 && bend.lookY > 0.4);
      assert.equal(exit.lookX, 0);
      assert.equal(exit.lookY, 0);
      assert.equal(exit.trailPumps, 1);
      assert.ok(exit.distance > bend.distance + 10);
    }
  } else if (flag('whip') || flag('skid')) {
    // Press Jump on the curved face of the takeoff. Swing out across
    // the hill, then try with and without the catch before landing.
    const scrub = { south: true, north: true, left: true };
    const release = flag('whip') ? pedal : scrub;
    for (const t of [92, 178, 279, 318, 381, 406, 417, 428, 438, 446]) await stateAt(t);
    const lip = await stateAt(449, { south: true, west: true });
    await stateAt(466);
    for (const t of [471, 480, 487, 494, 501]) await stateAt(t, scrub);
    const kick = await stateAt(502, release);
    for (const t of [510, 516, 524, 531]) await stateAt(t, release);
    await stateAt(535, { ...release, down: true });
    const catchPoint = await stateAt(548, release);
    await stateAt(556, release);
    const landing = await stateAt(560, release);
    if (landing) {
      assert.ok(lip.guideHeight > 2 && lip.guideFlight > 120);
      assert.equal(lip.trailFlight, 560 - 447 + 1);
      assert.ok(kick.kick < -0.8);
      assert.equal(catchPoint.trailAir, 102);
      assert.equal(landing.trailAir, 0);
      assert.ok(landing.lastJump > 17 && landing.lastJump < 18);
      assert.equal(landing.whips, +flag('whip'));
      assert.equal(landing.trailPumps, +flag('whip'));
      assert.equal(landing.sideways > 0, flag('skid'));
      assert.equal(landing.velocity > 13, flag('whip'));
    }
    for (const t of [568, 592, 624, 652, 702, 742, 826, 874]) await stateAt(t);
  } else if (flag('tour')) {
    // Brake at the overlook. Turn the head, switch to the outside
    // camera for a side-on view, then roll away in chase.
    await stateAt(474);
    await stateAt(569, { north: true });
    const pan = async (t, rx, ry, r = false) => stateAt(t, { north: true, r, axes: { rx, ry } });
    await pan(592, -0.27, 0.11);
    await pan(612, -0.57, 0.26);
    const stopped = await pan(664, -0.91, 0.29);
    await pan(696, -0.55, 0.34);
    await pan(718, -0.2, 0.17);
    await pan(748, 0, 0);
    await pan(751, 0, 0, true);
    await pan(778, 0.38, 0.18);
    const shoulder = await pan(831, 0.86, 0.28);
    await pan(858, 0.49, 0.19);
    await pan(887, 0, 0);
    await pan(890, 0, 0, true);
    const chase = await pan(938, 0, 0);
    await stateAt(1051);
    const away = await stateAt(1298);
    if (away) {
      assert.equal(stopped.velocity, 0);
      assert.equal(shoulder.camera, 1);
      assert.equal(chase.camera, 2);
      assert.equal(chase.distance, stopped.distance);
      assert.ok(away.distance > stopped.distance + 10);
    }
  } else if (flag('hop')) {
    await stateAt(493);
    await stateAt(496, { south: true, west: true });
    for (const t of [513, 530, 539, 546, 548]) await stateAt(t);
    const descending = await stateAt(551, { south: true, down: true });
    await stateAt(560);
    await stateAt(573);
    const landing = await stateAt(586);
    if (landing) {
      assert.ok(descending.trailAir > 50);
      assert.equal(landing.trailAir, 0);
      assert.equal(landing.trailPumps, 1);
      assert.equal(landing.trailJumps, 2);
    }
    for (const t of [611, 651, 690, 774, 823]) await stateAt(t);
  } else if (!section)
    for (const t of [
      71, 166, 236, 270, 301, 336, 361, 390, 410, 427, 439, 452, 465, 480, 505, 518, 530, 539, 546, 560, 573,
      611, 651, 690, 774, 823,
    ])
      await stateAt(t);
  if (flag('video')) {
    await call(
      'frame',
      { op: 'video', frames: at - start, steps, path: root + key + gpu + '.mp4' },
      cart.session,
    );
    const ride = await shot('ride');
    assert.equal(ride.tick, at);
    assert.equal(ride.hidden, +!flag('hud'));
    if (section === 'chain' || section === 'plunge') assert.equal(ride.longest, 3);
    if (section === 'grove') {
      assert.equal(ride.whips, 2);
      assert.equal(ride.longest, 3);
    }
    if (section === 'plunge' || section === 'grove') assert.equal(ride.trailPumps, 3);
    if (flag('tour')) assert.equal(ride.camera, 2);
    if (flag('hop') || flag('whip') || flag('quays')) assert.equal(ride.trailPumps, 1);
    if (flag('whip')) assert.equal(ride.whips, 1);
  }
}
// Open each version at the same path. Reload the save from disk
// after the finish to catch writes that only updated the results UI.
async function power(run) {
  cart = await openCart('skybreak', { gpu, seed: full ? null : 42, tag: 'skybreak-trail' });
  try {
    return await run();
  } finally {
    await cart.close();
  }
}
async function crownline() {
  await play(15);
  await tap('south');
  await tap('left');
  await tap('up');
  await tap('up');
}
if (full) {
  const cache = mkdtempSync(root + 'trail-save-');
  const scratch = cache + '/skybreak.wasc';
  process.env.GROUNDSWELL_CART_DIR = cache;
  try {
    let time = 0;
    if (upgrade) {
      copyFileSync(ROOT + '/build/skybreak-before-trail/skybreak.wasc', scratch);
      await power(async () => {
        await crownline(); // Sprint in v0.31
        await play(1041, { south: true });
        const old = await cart.state();
        assert.equal(old['game.phase'], 2);
        time = old['game.sprintBest'];
        assert.ok(time > 0);
      });
    }
    copyFileSync(cartridge, scratch);
    const record = await power(main);
    await power(async () => {
      await crownline();
      const trail = await shot('reload');
      assert.equal(trail.crownTrail, record);
      if (section === 'chain') assert.equal(trail.trailBest, 3);
      assert.equal(trail.trail, 1);
      await tap('up');
      const sprint = await cart.state();
      assert.equal(sprint['game.mode'], 4);
      assert.equal(sprint['game.sprintBest'], time);
      assert.equal(sprint['game.crownTrail'], record);
    });
  } finally {
    rmSync(cache, { recursive: true, force: true });
  }
} else await power(main);
