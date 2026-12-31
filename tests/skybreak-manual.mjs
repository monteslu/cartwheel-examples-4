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
  console.log(name, ...['tick', 'phase', 'mode', 'manuals', 'frontLift', 'overBalance', 'points'].map(
    k => state['game.' + k]));
  return state;
};
const ride = { south: true }, lift = { ...ride, up: true };
const retry = async () => { await play(3, { east: true }); await play(4); };
try {
  await play(15);
  await play(3, ride);
  await play(4);
  await play(3, { down: true });
  await play(3);
  await play(3, { r: true });
  await play(3);
  await play(16, ride);
  await play(48, lift);
  assert.ok((await shot('manual'))['game.frontLift'] > .7);
  await play(28, ride);
  const good = await shot('touchdown');
  assert.equal(good['game.manuals'], 1);
  assert.ok(good['game.points'] > 150);
  await retry();
  await play(16, ride);
  await play(75, lift);
  assert.equal((await shot('drop'))['game.overBalance'], 1);
  await play(30, ride);
  assert.equal((await h.state())['game.manuals'], 0);
  if (process.argv.includes('--video')) {
    await retry();
    const steps = [[16,ride],[48,lift],[9,ride],[20,lift],[33,ride]].map(
      ([frames, buttons]) => ({ frames, input: { ports: [buttons] } }));
    await call('frame', { op:'video', frames:126, steps, path:dir+'/manual-'+gpu+'.mp4' }, h.session);
    assert.equal((await h.state())['game.manuals'], 1);
  }
} finally {
  await h.close();
}
