// Carry an existing manual through the upgrade. Reopen both steering
// leaderboards after a new gold and keep the old record on each load.
import { strict as assert } from 'node:assert';
import { copyFileSync, mkdtempSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { call, cartPath, openCart, ROOT } from './lib/romdev.mjs';
const gpu = process.argv[2] || 'webgpu';
const source = cartPath('skybreak');
const work = mkdtempSync(join(tmpdir(), 'skybreak-bigair-'));
const path = join(work, 'skybreak.wasc');
process.env.GROUNDSWELL_CART_DIR = work;
let cart;
const pedal = { south: true };
async function play(n, pad = {}) {
  await call('input', { op: 'set', ports: [pad] }, cart.session);
  await cart.step(n);
}
async function tap(btn) {
  await play(3, { [btn]: true });
  await play(3);
}
async function read(k) {
  return (await cart.state())['game.' + k];
}
async function run(fn) {
  cart = await openCart('skybreak', { gpu, seed: null, tag: 'skybreak-bigair-save' });
  try {
    await play(16);
    for (const b of ['south', 'left', 'up', 'up']) await tap(b);
    assert.equal(await read('mode'), 5);
    assert.equal(await read('route'), 6);
    await fn();
  } finally {
    await cart.close();
  }
}
async function board() {
  assert.equal(await read('bestBalance'), 471);
  await tap('west');
  await tap('north');
  assert.equal(await read('guide'), 2);
  assert.equal(await read('jumpId'), 19);
}
try {
  copyFileSync(join(ROOT, 'build/skybreak-047/skybreak.wasc'), path);
  await run(async () => {
    const jump = { ...pedal, west: true };
    await play(447, pedal);
    await play(147, jump);
    for (let i = 0; i < 8; i++) {
      await play(4, pedal);
      await play(8, jump);
    }
    await play(32, pedal);
    assert.equal(await read('bestBalance'), 471);
    assert.equal(await read('jumpBest'), undefined);
  });
  copyFileSync(source, path);
  await run(async () => {
    await board();
    assert.equal(await read('jumpBest'), 0);
    await play(232, pedal);
    await play(4, { ...pedal, west: true });
    await play(111, pedal);
    await play(17, { ...pedal, down: true });
    await play(65, pedal);
    assert.equal(await read('jumpFilm'), 1);
    assert.equal(await read('jumpMedal'), 3);
    assert.equal(await read('jumpBest'), 615);
    assert.equal(await read('jumpNew'), 1);
    await tap('west');
    assert.equal(await read('guide'), 2);
    assert.equal(await read('jumpBest'), 615);
  });
  await run(async () => {
    await board();
    assert.equal(await read('jumpMedal'), 3);
    assert.equal(await read('jumpBest'), 615);
    await tap('north');
    assert.equal(await read('direct'), 1);
    assert.equal(await read('jumpBest'), 0);
    await tap('north');
    assert.equal(await read('jumpBest'), 615);
    await tap('right');
    assert.equal(await read('jumpBest'), 0);
    await tap('left');
    assert.equal(await read('jumpBest'), 615);
    await tap('east');
    assert.equal(await read('bestBalance'), 471);
    assert.equal(await read('guide'), 0);
    assert.equal(await read('practice'), 0);
    console.log('Saved Big Air gold, old manual and both steering tables survived reload.');
  });
} finally {
  rmSync(work, { recursive: true, force: true });
}
