import { mkdirSync, readFileSync } from 'node:fs';
import assert from 'node:assert/strict';
import { openCart, ROOT, call } from './lib/romdev.mjs';

const dir = ROOT + '/out/gate/skybreak';
mkdirSync(dir, { recursive: true });
const gpu = process.argv[2] || 'webgpu';
const h = await openCart('skybreak', { gpu, seed: 42, tag: 'skybreak' });
const play = async (n, buttons = {}) => {
  await call('input', { op: 'set', ports: [buttons] }, h.session);
  await h.step(n);
};
const shot = async (name) => {
  await h.shot(dir + '/' + name + '-' + gpu + '.png');
  const state = await h.state();
  console.log(
    name,
    ...['tick', 'phase', 'mode', 'points', 'combo', 'pumped', 'tricks', 'carves'].map(
      (k) => state['game.' + k],
    ),
  );
  return state;
};
const ride = { south: true };
const jump = { ...ride, west: true };
const run = [
  [126, ride],
  [11, { ...ride, left: true }],
  [26, ride],
  [3, jump],
  [6, ride],
  [3, jump],
  [16, ride],
  [4, { ...ride, down: true }],
  [32, ride],
];
const video = process.argv.includes('--video');
const videoFrames = run.reduce((sum, [n]) => sum + n, 0);
try {
  await play(15);
  await play(3, ride);
  await play(4);
  await shot('race-menu');
  await play(3, { down: true });
  await play(3);
  assert.equal((await shot('style-menu'))['game.mode'], 1);
  await play(3, { r: true });
  await play(3);
  await play(54, { ...ride, right: true });
  await play(21, { ...ride, left: true });
  await play(10, ride);
  const carve = await shot('carve');
  assert.equal(carve['game.carves'], 1);
  await play(3, { east: true });
  await play(4);
  if (video) {
    const steps = run.map(([frames, buttons]) => ({ frames, input: { ports: [buttons] } }));
    await call(
      'frame',
      { op: 'video', frames: videoFrames, steps, path: dir + '/style-' + gpu + '.mp4' },
      h.session,
    );
  } else {
    for (const [n, buttons] of run) await play(n, buttons);
  }
  const landed = await shot('style-landing');
  assert.equal(landed['game.tricks'], 1);
  assert.ok(landed['game.pumped'] > 0);
  assert.equal(landed['game.combo'], 2);
  assert.equal(landed['game.points'], 1500);
  await play(3, { east: true });
  await play(4);
  if (process.argv.includes('--finish')) {
    const line = '.' + readFileSync(ROOT + '/tests/skybreak.inputs', 'utf8').trim();
    const entries = [];
    let frame = h.frame + (video ? videoFrames : 0);
    for (const [run] of line.matchAll(/(.)\1*/g)) {
      const buttons = ['south'];
      if (/[lL]/.test(run)) buttons.push('left');
      if (/[rR]/.test(run)) buttons.push('right');
      if (/[lr_]/.test(run)) buttons.push('west');
      entries.push({ frame, until: frame + run.length, buttons });
      frame += run.length;
    }
    const prior = await h.state();
    await h.timeline(entries, frame);
    const end = await shot('style-finish');
    assert.equal(end['game.phase'], 2);
    assert.equal(end['game.gates'], 23);
    assert.equal(end['game.bestPoints'], Math.max(prior['game.bestPoints'], end['game.points']));
    assert.equal(end['game.cloudspireBest'], prior['game.cloudspireBest']);
    await play(24, { l: true });
    const past = await shot('style-replay');
    assert.equal(past['game.replayRun'], 1);
    assert.ok(past['game.tick'] < end['game.tick']);
    await play(1, { south: true });
    const restored = await h.state();
    for (const k of ['phase', 'tick', 'points', 'bestPoints', 'gates'])
      assert.equal(restored['game.' + k], end['game.' + k], k);
  }
} finally {
  await h.close();
}
