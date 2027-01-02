// Earn the Volt with controller input on three different jumps. Write a
// fourth result through the previous save format, then reopen the first three.
import { strict as assert } from 'node:assert';
import { copyFileSync, mkdtempSync, rmSync, mkdirSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { call, cartPath, openCart, ROOT } from './lib/romdev.mjs';
import { checkWorld } from './lib/skybreak-frame.mjs';
const gpu = process.argv[2] || 'webgpu';
const rollback = process.argv.includes('--rollback');
const previous = join(ROOT, 'build/skybreak-053/skybreak.wasc');
const dir = join(ROOT, 'out/skybreak-volt');
mkdirSync(dir, { recursive: true });
const marks = [
  [232, 362, 615], // The Plunge
  [317, 433, 400], // Skyline
  [307, 405, 329], // Saddle
  [212, 360, 537], // High Pasture
];
const source = cartPath('skybreak');
const work = mkdtempSync(join(tmpdir(), 'skybreak-volt-'));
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
  cart = await openCart('skybreak', { gpu, seed: null, tag: 'skybreak-volt-save' });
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
async function snap(key) {
  const file = join(dir, key + '-' + gpu + '.png');
  await cart.shot(file);
  if (key !== 'guide') checkWorld(file);
}
async function board() {
  await tap('west');
  await tap('north');
  assert.equal(await read('guide'), 2);
  assert.equal(await read('jumpId'), 19);
}
async function score(i, twice = true) {
  const [hop, land, peak] = marks[i];
  const roll = hop + 12,
    release = roll + Math.round(0.735 * (land - roll));
  assert.equal(await read('jumpId'), 19 + i);
  assert.equal(await read('jumpBest'), 0);
  await play(hop, pedal);
  await play(4, { ...pedal, west: true });
  await play(roll - hop - 3, pedal);
  if (twice) {
    const pull = { ...pedal, up: true };
    await play(12, pull);
    await play(3, { ...pull, west: true });
    await play(release - roll - 15, pull);
  } else await play(release - roll, pedal);
  await play(land - 16 - release, pedal);
  await play(17, { ...pedal, down: true });
  await play(53, pedal);
  assert.equal(await read('jumpFilm'), 1);
  assert.equal(await read('jumpBest'), peak);
  assert.equal(await read('jumpMedal'), twice ? 4 : 3);
  if (twice) {
    assert.equal(await read('jumpTrick'), 3);
    assert.equal(await read('bestTurns'), 2);
    assert.equal(await read('multiCount'), i === 3 ? 3 : i + 1);
    if (i === 3) await snap('unlocked');
  }
  console.log('Recorded', i, peak, await read('jumpMedal'), await read('multiCount'));
  await tap('west');
  assert.equal(await read('guide'), 2);
}
try {
  copyFileSync(source, path);
  await run(async () => {
    await board();
    for (let i = 0; i < 4; i++) {
      if (i) await tap('right');
      if (i !== 2) await score(i);
    }
    assert.equal(await read('paint'), 8);
    await snap('board');
    await tap('north');
    assert.equal(await read('multiCount'), 0);
    assert.equal(await read('paint'), 0);
    await tap('north');
    assert.equal(await read('multiCount'), 3);
    await tap('east');
    await tap('west');
    await snap('guide');
    for (const finish of [0, 8]) {
      await tap('r');
      assert.equal(await read('paint'), finish);
    }
  });
  if (rollback) {
    copyFileSync(previous, path);
    await run(async () => {
      await board();
      assert.equal(await read('jumpBest'), 615);
      assert.equal(await read('jumpMedal'), 4);
      assert.equal(await read('bestTurns'), undefined);
      await tap('right');
      await tap('right');
      await score(2, false);
    });
    copyFileSync(source, path);
  }
  await run(async () => {
    await board();
    assert.equal(await read('paint'), 8);
    for (let i = 0; i < 4; i++) {
      if (i) await tap('right');
      assert.equal(await read('multiCount'), 3);
      assert.equal(await read('bestTurns'), i === 2 ? 0 : 2);
      assert.equal(await read('jumpBest'), i === 2 && !rollback ? 0 : marks[i][2]);
      assert.equal(await read('jumpMedal'), i === 2 ? (rollback ? 3 : 0) : 4);
    }
    await tap('down');
    assert.equal(await read('route'), 0);
    assert.equal(await read('paint'), 8);
    if (!(await read('hidden'))) await tap('l');
    const views = (4 - (await read('camera'))) % 3;
    for (let i = 0; i < views; i++) await tap('r');
    assert.equal(await read('camera'), 1);
    await play(250, pedal);
    await snap('coast');
    await play(62, pedal);
    await play(4, { ...pedal, west: true });
    await play(79, pedal);
    await snap('flight');
    console.log('Volt carried to Sky Gate after reload, independent steering choices intact.');
  });
} finally {
  rmSync(work, { recursive: true, force: true });
}
