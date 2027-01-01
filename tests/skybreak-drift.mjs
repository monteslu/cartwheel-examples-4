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
  console.log(name, ...['tick', 'phase', 'mode', 'drifts', 'drift', 'driftCatch', 'points'].map(
    k => state['game.' + k]));
  return state;
};
const ride = { south: true }, brake = { north: true, right: true };
const retry = async () => { await play(3, { east: true }); await play(4); };
try {
  await play(15);
  await play(3, ride);
  await play(4);
  await play(3, { down: true });
  await play(3);
  await play(3, { r: true });
  await play(3);
  const steer = { ...ride, left: true };
  const line = [[62, ride], [15, brake], [11, steer], [32, ride]];
  await play(62, ride);
  await play(15, brake);
  const out = await shot('drift');
  assert.ok(out['game.drift'] > .7);
  assert.ok(out['game.driftCatch'] > 0);
  await play(11, steer);
  const good = await shot('catch');
  assert.equal(good['game.drifts'], 1);
  assert.equal(good['game.points'], 300);
  await play(32, ride);
  assert.equal((await shot('straight'))['game.phase'], 1);
  await retry();
  await play(62, ride);
  await play(15, brake);
  await play(18, ride);
  assert.equal((await h.state())['game.drifts'], 0);
  if (process.argv.includes('--video')) {
    await retry();
    const steps = line.map(([frames, buttons]) => ({ frames, input: { ports: [buttons] } }));
    await call('frame', { op: 'video', frames: 120, steps, path: dir + '/drift-' + gpu + '.mp4' }, h.session);
    assert.equal((await h.state())['game.drifts'], 1);
  }
} finally {
  await h.close();
}
