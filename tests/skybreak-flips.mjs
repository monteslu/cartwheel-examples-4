// Trigger and catch a flip with ordinary gamepad inputs. Inspect the
// release cue, inverted rig, two failure cases and the selected view.
import assert from 'node:assert/strict';
import { mkdirSync } from 'node:fs';
import { call, openCart, ROOT } from './lib/romdev.mjs';
import { checkWorld } from './lib/skybreak-frame.mjs';

const dir = ROOT + '/out/gate/skybreak';
mkdirSync(dir, { recursive: true });
const gpu = process.argv[2] || 'webgpu';
const flag = name => process.argv.includes('--' + name);
const h = await openCart('skybreak', { gpu, seed: 42, tag: 'skybreak-flips' });
const play = async (frames, buttons = {}) => {
  await call('input', { op: 'set', ports: [buttons] }, h.session);
  await h.step(frames);
};
const tap = async key => {
  await play(3, { [key]: true });
  await play(3);
};
const shot = async name => {
  const path = dir + '/flip-' + name + '-' + gpu + '.png';
  await h.shot(path);
  if (name !== 'guide') checkWorld(path);
  const s = await h.state();
  console.log(name, ...['tick', 'phase', 'camera', 'flip', 'flipStart', 'spot', 'flips', 'pumped',
    'sideways', 'points', 'gates', 'cleared', 'replay'].map(k => s['game.' + k]));
  return s;
};
const ride = { south: true };
const jump = { ...ride, west: true };
const pull = { ...ride, up: true };
const launch = { ...pull, west: true };
const pump = { ...ride, down: true };
const start = [[126, ride], [11, { ...ride, left: true }], [26, ride], [3, jump], [2, ride], [3, launch]];
const drive = async seq => {
  for (const [n, buttons] of seq) await play(n, buttons);
};
try {
  await play(15);
  await tap('south');
  await tap('west');
  assert.equal((await shot('guide'))['game.guide'], 1);
  await tap('east');
  await tap('down');
  await tap('r');
  assert.equal((await h.state())['game.mode'], 1);
  await drive(start);
  await play(6, ride);
  await shot('early-open');
  await play(38, ride);
  const early = await shot('early');
  assert.equal(early['game.flips'], 0);
  assert.equal(early['game.spot'], -1);
  assert.ok(early['game.sideways'] > 0);
  await tap('east');
  await drive(start);
  await play(42, pull);
  const late = await shot('late');
  assert.equal(late['game.spot'], -2);
  assert.equal(late['game.flips'], 0);
  assert.ok(late['game.sideways'] > 0);
  await tap('east');
  await drive(start);
  assert.ok((await shot('lift'))['game.flip'] > 0);
  await play(7, pull);
  await shot('tuck');
  await play(8, pull);
  const apex = await shot('inverted');
  assert.equal(apex['game.spot'], 0);
  await play(4, pull);
  await play(4, pump);
  assert.equal((await shot('unfold'))['game.spot'], 1);
  await play(9, ride);
  await shot('wheels');
  await play(6, ride);
  const clean = await shot('pump');
  assert.equal(clean['game.flips'], 1);
  assert.equal(clean['game.points'], 2100);
  assert.equal(clean['game.sideways'], 0);
  assert.ok(clean['game.pumped'] > 0);
  await play(19, ride);
  const back = await shot('return');
  assert.equal(back['game.camera'], 1);
  assert.equal(back['game.phase'], 1);
} finally {
  await h.close();
}
