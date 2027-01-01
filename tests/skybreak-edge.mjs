// Use a real controller sequence for the ride, the fault recovery
// cases, and the uncut films of the outside line.
import assert from 'node:assert/strict';
import { mkdirSync } from 'node:fs';
import { call, openCart, ROOT } from './lib/romdev.mjs';
import { checkWorld } from './lib/skybreak-frame.mjs';
const gpu = process.argv[2] || 'webgpu';
const want = k => process.argv.includes('--' + k);
const film = want('video'),
  hidden = want('clean');
const camera = want('chase') ? 2 : want('shoulder') ? 1 : 0;
const dir = ROOT + '/out/skybreak-edge/';
mkdirSync(dir, { recursive: true });
const key = dir + (hidden ? 'clean-' : 'hud-') + ['helmet', 'shoulder', 'chase'][camera] + '-';
const cart = await openCart('skybreak', { gpu, seed: 42, tag: 'skybreak-edge' });
const pedal = { south: true };
const tuck = want('trigger') ? { ...pedal, axes: { rt: 0.84 } } : { ...pedal, down: true };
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
async function snap(name) {
  const s = await read();
  console.log(
    name,
    s.tick,
    s.phase,
    s.velocity?.toFixed(1),
    s.distance.toFixed(2),
    s.x.toFixed(2),
    s.edgeMetres?.toFixed(2),
    s.edgeReady,
    s.edgeRuns,
    s.edgeLast?.toFixed(2),
    s.bestEdge,
    s.edgeGain?.toFixed(2),
    s.flips,
    s.pumped,
    s.trailAir,
  );
  if (!film) {
    const file = key + name + '-' + gpu + '.png';
    await cart.shot(file);
    if (s.phase === 1 && s.tick > 3 && !s.replay) checkWorld(file);
  }
  return s;
}
const out = { ...tuck, left: true },
  inside = { ...tuck, right: true };
try {
  await play(15);
  for (const k of ['south', 'left', 'up', 'up']) await tap(k);
  if (want('trigger')) {
    await play(4, { axes: { rt: 0.92 } });
    await play(3);
  }
  const menu = await read();
  assert.equal(menu.mode, 5);
  assert.equal(menu.route, 6);
  for (let i = 0; i < (camera + 3 - menu.camera) % 3; i++) await tap('r');
  if (!!menu.hidden !== hidden) await tap('l');
  const start = 6;
  await play(start + 1, out);
  let now = start;
  const steps = [];
  async function to(t, pad = pedal) {
    const frames = t - now;
    assert.ok(frames > 0);
    now = t;
    if (film) {
      steps.push({ frames, input: { ports: [pad] } });
      return;
    }
    await play(frames, pad);
    const s = await snap(t);
    assert.equal(s.phase, 1);
    assert.equal(s.tick, t);
    if (t === 65) assert.ok(s.edgeMetres > 1.9 && !s.edgeReady);
    if (t === 75) assert.equal(s.edgeReady, 1);
    if (t >= 90) {
      assert.equal(s.edgeRuns, t < 705 ? 1 : 2);
      assert.ok(s.edgeLast >= (t < 705 ? 3 : 36) && s.edgeGain > 1);
      if (t === 567) assert.ok(s.flips === 1 && s.pumped > 0);
      if (t === 682) assert.ok(s.edgeReady && s.edgeMetres > 28);
      if (t >= 705) assert.equal(s.bestEdge, 369);
      assert.equal(s.bestEdge, Math.round(10 * s.edgeLast));
    }
  }
  for (const t of [35, 49, 55]) await to(t, out);
  for (const t of [60, 65, 70, 75, 76]) await to(t, inside);
  await to(78, { ...pedal, right: true });
  for (const t of [82, 84, 90, 124, 150, 209]) await to(t);
  if (!want('retry')) {
    for (const t of [256, 287, 324, 369, 404, 432, 449]) await to(t);
    // Hop and rotate at the first crest. Pump, then take the outside
    // of the chalk spur with a few short corrections towards the valley.
    await to(452, { ...pedal, west: true });
    await to(461);
    for (const t of [469, 483, 492, 501, 509, 518, 528, 536]) await to(t, { ...pedal, up: true });
    await to(545);
    await to(567, tuck);
    await to(580);
    await to(598, out);
    for (const t of [603, 609, 613]) await to(t, tuck);
    for (const t of [621, 626]) await to(t, out);
    for (const t of [632, 641]) await to(t, tuck);
    await to(654, out);
    await to(669, tuck);
    await to(682, out);
    for (const t of [687, 693, 699, 704, 705, 706]) await to(t, inside);
    for (const t of [719, 739, 763, 786, 805, 842, 906]) await to(t);
  }
  if (film) {
    await call('frame', { op: 'video', steps, frames: now - start, path: key + gpu + '.mp4' }, cart.session);
    const end = await snap('end');
    assert.equal(end.tick, now);
    assert.equal(end.flips, 1);
    assert.equal(end.edgeRuns, 2);
    assert.equal(end.bestEdge, 369);
  } else if (want('retry')) {
    await play(140, out);
    const fall = await snap('fall');
    assert.equal(fall.phase, 4);
    assert.equal(fall.edgeReady, 0);
    assert.equal(fall.edgeRuns, 1);
    await play(90);
    await play(8, pedal);
    const fresh = await snap('fresh');
    assert.equal(fresh.phase, 1);
    assert.equal(fresh.edgeRuns, 0);
    assert.equal(fresh.bestEdge, fall.bestEdge);
    await play(88, out);
    await play(110);
    await tap('east');
    const home = await snap('menu');
    assert.equal(home.phase, 0);
    assert.equal(home.bestEdge, fresh.bestEdge);
    await tap('north');
    const direct = await read();
    assert.equal(direct.direct, 1);
    assert.equal(direct.bestEdge, 0);
    await tap('north');
    assert.equal((await read()).bestEdge, home.bestEdge);
  }
} finally {
  await cart.close();
}
