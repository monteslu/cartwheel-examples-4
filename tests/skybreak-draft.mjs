import assert from 'node:assert/strict';
import { mkdirSync } from 'node:fs';
import { call, openCart, ROOT } from './lib/romdev.mjs';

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
  console.log(name, ...['tick', 'phase', 'distance', 'rival', 'draft', 'passes', 'gates'].map(
    k => state['game.' + k]));
  return state;
};
const ride = { south: true };
try {
  await play(15);
  await play(3, ride);
  await play(4);
  await play(3, { r: true });
  await play(4);
  const tuck = { ...ride, down: true };
  const run = [[1, ride], [62, tuck], [32, tuck], [14, tuck], [17, { ...tuck, left: true }],
    [24, tuck], [3, { ...ride, west: true }], [51, ride]];
  for (const [i, [n, buttons]] of run.entries()) {
    await play(n, buttons);
    if (i === 1) assert.ok((await shot('draft'))['game.draft'] > .6);
    if (i === 2) await shot('pair');
    if (i === 3) assert.equal((await shot('pass'))['game.passes'], 1);
  }
  const landing = await shot('draft-landing');
  assert.equal(landing["game.gates"], 1);
  assert.equal(landing['game.cleared'], 1);
  assert.equal(landing['game.phase'], 1);
  assert.ok(landing['game.distance'] > landing['game.rival']);
  if (process.argv.includes('--video')) {
    await play(3, { east: true });
    await play(4);
    const steps = run.map(([frames, buttons]) => ({ frames, input: { ports: [buttons] } }));
    await call('frame', { op: 'video', frames: steps.reduce((a, step) => a + step.frames, 0),
      steps, path: dir + '/draft-' + gpu + '.mp4' }, h.session);
    assert.equal((await h.state())['game.passes'], 1);
  }
} finally {
  await h.close();
}
