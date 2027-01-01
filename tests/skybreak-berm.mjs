// Pump the bank twice, whip over the crest and jump to the downhill
// fork. The same pad sequence drives both stills and the uncut replay.
import assert from 'node:assert/strict';
import { mkdirSync } from 'node:fs';
import { call, openCart, ROOT } from './lib/romdev.mjs';
import { checkWorld } from './lib/skybreak-frame.mjs';
const gpu = process.argv[2] || 'webgpu';
const want = k => process.argv.includes('--' + k);
const inverted = want('flip');
const sky = want('eagle') || inverted;
const film = want('video'),
  tour = want('switch'),
  hidden = want('clean');
const camera = tour ? 0 : want('chase') ? 2 : want('shoulder') ? 1 : 0;
const dir =
  ROOT + (inverted ? '/out/skybreak-somersault/' : sky ? '/out/skybreak-eagle/' : '/out/skybreak-berm/');
mkdirSync(dir, { recursive: true });
const key =
  dir + (hidden ? 'clean-' : 'hud-') + (tour ? 'tour' : ['helmet', 'shoulder', 'chase'][camera]) + '-';
const cart = await openCart('skybreak', { gpu, seed: 42, tag: 'skybreak-berm' });
const pedal = { south: true };
const tuck = { ...pedal, down: true };
const climb = { ...tuck, right: true };
const compress = { ...tuck, left: true };
const descend = { ...pedal, left: true };
const hop = { ...pedal, west: true };
const whip = { ...descend, north: true };
async function play(n, pad = {}) {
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
      .map(([k, v]) => [k.slice(5), v]),
  );
}
const start = 24,
  end = 1524;
let view = camera;
const wing = a => [a.eagleTick, a.quillX, a.quillY, a.quillZ, a.flip, a.flipStart, a.offAxis, a.spot];
let feather;
const steps = [];
async function inspect(t) {
  const s = await read();
  assert.equal(s.tick, t);
  assert.equal(s.phase, 1);
  if (sky) {
    if (t === 489) feather = wing(s);
    assert.equal(s.sunset, 1);
    if (s.distance >= 8.5) assert.ok(s.eagleTick > 0 && s.eagleTick <= t);
    else assert.equal(s.eagleTick, 0);
  }
  assert.equal(s.trail, 1);
  assert.equal(s.hidden, Number(hidden));
  assert.equal(s.camera, view);
  assert.equal(s.bermPumps, t < 146 ? 0 : t < 836 ? 1 : 2);
  if (!film) {
    const file = key + t + '-' + gpu + '.png';
    await cart.shot(file);
    checkWorld(file);
  }
  console.log(
    t,
    s.distance.toFixed(2),
    s.velocity.toFixed(2),
    s.x.toFixed(2),
    s.bankHeight.toFixed(2),
    s.bermLoad,
    s.bermReady,
    s.bermPumps,
    s.bermGain.toFixed(2),
    s.whips,
    s.sweepMoves,
  );
  if (t === 128) assert.ok(s.bankHeight > 0.72 && s.bermLoad === 10 && !s.bermReady);
  if (t === 140 || t === 145 || t === 835) assert.equal(s.bermReady, 1);
  if (t === 146) assert.ok(s.bermGain > 0.95 && s.bermGain < 1.1 && !s.bermReady);
  if (inverted && t === 487) assert.ok(s.flip > 0 && s.spot === 0);
  if (inverted && t === 501) assert.equal(s.spot, 1);
  if (t === 539) assert.ok((inverted ? s.flips : s.whips) === 1 && s.pumped > 0);
  if (t === 1282) assert.ok(s.x < -3 && s.pumped > 0);
  if (t === end) assert.ok(s.distance > 152 && (inverted ? s.flips : s.whips) === 1);
}
try {
  await play(15);
  for (const k of ['south', 'left', 'up', 'up']) await tap(k);
  const menu = await read();
  assert.equal(menu.mode, 5);
  assert.equal(menu.route, 6);
  for (let i = 0; i < (camera + 3 - menu.camera) % 3; i++) await tap('r');
  if (!!menu.hidden !== hidden) await tap('l');
  await play(start + 1, pedal);
  let now = start;
  async function to(t, pad = pedal, shot = true) {
    const frames = t - now;
    assert.ok(frames > 0);
    if (tour && [356, 668, 1048].includes(t)) {
      view = (view + 1) % 3;
      pad = { ...pad, r: true };
    }
    if (film) steps.push({ frames, input: { ports: [pad] } });
    else {
      await play(frames, pad);
      if (shot) await inspect(t);
    }
    now = t;
  }
  await to(72, pedal, false);
  for (const t of [113, 124, 128]) await to(t, climb);
  for (const t of [140, 145]) await to(t, compress);
  await to(146, descend);
  await to(148, descend, false);
  for (const t of sky
    ? [158, 183, 222, 266, 284, 301, 317, 332, 356, 369, 378, 387, 398, 410, 419, 425, 432, 438]
    : [158, 183, 213, 284, 332, 356, 398, 425, 438])
    await to(t);
  await to(442, hop, false);
  if (sky) await to(447);
  await to(453);
  if (inverted) {
    for (const t of [454, 464, 471, 482, 487, 489, 495, 500]) await to(t, { ...pedal, up: true });
    for (const t of [501, 508, 513]) await to(t);
  } else {
    const glance = camera || tour ? { rx: 0.15, ry: -0.23 } : { rx: -0.21, ry: 0.15 };
    for (const t of sky ? [459, 465, 472, 478, 483, 487, 489] : [472, 487, 489])
      await to(t, { ...whip, axes: glance });
    if (sky) await to(495, { ...pedal, axes: glance });
    await to(502, { ...pedal, axes: glance });
    if (sky) {
      await to(508);
      await to(513);
    }
  }
  await to(518);
  if (sky) {
    await to(524, tuck);
    await to(531, tuck);
  }
  await to(536, tuck);
  for (const t of sky
    ? [539, 546, 555, 566, 578, 590, 607, 624, 649, 668, 696, 727, 763]
    : [539, 566, 607, 668, 727, 763])
    await to(t);
  if (sky && !film && want('rewind')) {
    assert.equal(now, 763);
    await play(22, { ...pedal, l: true });
    const last = await read();
    assert.equal(last.tick, 784);
    assert.equal(last.replay, 1);
    assert.ok(feather[0] > 0 && Math.abs(feather[3]) > 10);
    // First press rewinds one tick, continued presses rewind three.
    await play(99, { north: true });
    await play(2);
    const same = await read();
    assert.equal(same.tick, 489);
    assert.deepEqual(wing(same), feather);
    await tap('r');
    await tap('r');
    await tap('l');
    const side = await read();
    assert.equal(side.lens, 2);
    assert.deepEqual(wing(side), feather);
    await cart.shot(key + 'overflight-' + gpu + '.png');
    // Scrub past the six-second buffer to clamp on the oldest pre-input tick.
    await play(41, { north: true });
    await play(1);
    const before = await read();
    assert.equal(before.tick, last.tick - 361);
    assert.notDeepEqual(wing(before), feather);
    await play(1, { west: true });
    await play((489 - before.tick) * 2 - 1);
    const after = await read();
    assert.equal(after.tick, 489);
    assert.deepEqual(wing(after), feather);
    await tap('east');
    const back = await read();
    assert.equal(back.replay, 0);
    assert.equal(back.tick, last.tick + 5);
    console.log('Replay follows the outer primary at tick 489', feather);
  } else if (!sky || film || want('full')) {
    for (const t of [807, 818]) await to(t, climb);
    for (const t of [826, 835]) await to(t, compress);
    await to(839, descend);
    for (const t of [850, 873, 924, 1007, 1048, 1081, 1109, 1124]) await to(t);
    await to(1151, descend);
    await to(1170, descend);
    await to(1174, { ...descend, west: true }, false);
    await to(1186, descend);
    for (const t of [1202, 1218, 1234, 1248]) await to(t, { ...pedal, axes: { rx: -0.28, ry: 0.25 } });
    await to(1260, tuck);
    for (const t of [1282, 1303, 1334, 1378, 1426, 1476, end]) await to(t);
  }
  if (film) {
    await call('frame', { op: 'video', steps, frames: end - start, path: key + gpu + '.mp4' }, cart.session);
    await inspect(end);
  }
} finally {
  await cart.close();
}
