// Verify the live menu and its input handoff before moving a wheel.
import assert from 'node:assert/strict';
import { mkdirSync } from 'node:fs';
import { join } from 'node:path';
import { call, openCart, ROOT } from './lib/romdev.mjs';
import { checkWorld } from './lib/skybreak-frame.mjs';

const gpu = process.argv[2] || 'webgpu';
const tag = 'skybreak-title';
const dir = join(ROOT, 'out', tag);
mkdirSync(dir, { recursive: true });
const cart = await openCart('skybreak', { gpu, seed: 42, tag });
async function play(frames, pad = {}) {
  await call('input', { op: 'set', ports: [pad] }, cart.session);
  await cart.step(frames);
}
async function tap(button) {
  await play(3, { [button]: true });
  await play(3);
}
async function frame(name, item, screen = 1) {
  const s = await cart.state();
  console.log(name, s['shell.screen'], s['shell.item'], s['game.demo'], s['game.tick'], s['game.route']);
  const file = join(dir, name + '-' + gpu + '.png');
  await cart.shot(file);
  if (screen === 1) checkWorld(file);
  assert.equal(s['shell.screen'], screen);
  if (item !== null) assert.equal(s['shell.item'], item);
  assert.equal(s['game.demo'], 0);
  if (screen === 1) assert.ok(s['game.wind'] > .04, 'ridge wind missing on ' + name);
  if (screen === 5) assert.equal(s['game.wind'], 0);
  assert.equal(s['game.tick'], 0);
  return s;
}
async function pointerCheck(mouse) {
  const id = mouse ? 0 : 2;
  const click = async (x, y) => {
    const pointer = (left, active) => call('input', { op: 'pointer', id, x, y, left, active }, cart.session);
    await pointer(true, true);
    await cart.step(2);
    await pointer(false, mouse);
    await cart.step(6);
  };
  await play(46);
  await frame('launch', 0);
  await click(790, 506);
  await frame('outside', 0);
  await click(244, 500);
  const grid = await frame('race', null, 3);
  assert.equal(grid['game.river'], 1);
  await tap('east');
  await tap('east');
  await play(330);
  assert.equal((await cart.state())['game.demo'], 1);
  await cart.shot(join(dir, 'demo-' + gpu + '.png'));
  await click(960, 384);
  await frame('cancel', 0);
  await play(330);
  const demo = await cart.state();
  assert.equal(demo['game.demo'], 1);
  await click(mouse ? 1684 : 1314, 965);
  const live = await cart.state();
  await cart.shot(join(dir, (mouse ? 'mouse-' : 'touch-') + gpu + '.png'));
  console.log('demo choice', live['shell.screen'], live['game.demo'], live['game.tick'], live['game.phase']);
  assert.equal(live['shell.screen'], 3);
  assert.equal(live['game.demo'], 0);
  assert.equal(live['game.route'], demo['game.route']);
  assert.equal(live['game.phase'], mouse ? 0 : 1);
  assert.equal(live['game.practice'], +!mouse);
  if (mouse) assert.equal(live['game.tick'], 0);
  else assert.ok(live['game.tick'] > demo['game.tick']);
}
async function padCheck() {
  await play(12);
  await frame('play', 0);
  await play(34);
  await frame('launch', 0);
  await play(42);
  await frame('lift', 0);
  await play(68);
  await frame('glide', 0);
  await play(55);
  await frame('turn', 0);
  await play(61);
  await frame('edge', 0);
  await tap('down');
  await play(28);
  await frame('duel', 1);
  await tap('down');
  await frame('gates', 2);
  await tap('down');
  await frame('ridge', 3);
  await tap('down');
  await frame('cross', 4);
  await tap('down');
  await frame('preferences', 5);
  await tap('south');
  await frame('settings', null, 5);
  await tap('east');
  await frame('return', 5);
  for (let i = 0; i < 5; i++) await tap('up');
  await tap('start');
  await play(7);
  const s = await frame('ready', null, 3);
  assert.equal(s['game.route'], 0);
}
try {
  if (process.argv.includes('--mouse') || process.argv.includes('--touch'))
    await pointerCheck(process.argv.includes('--mouse'));
  else await padCheck();
} finally {
  await cart.close();
}
