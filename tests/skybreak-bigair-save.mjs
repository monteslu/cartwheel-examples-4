// Carry an existing manual through the upgrade. Reopen both steering
// leaderboards after a new gold and keep the old record on each load.
// --diamond upgrades that gold in place and checks both directions
// with a pre-Diamond cart using the very same player save.
import { strict as assert } from 'node:assert';
import { copyFileSync, mkdtempSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { call, cartPath, openCart, ROOT } from './lib/romdev.mjs';
const gpu = process.argv[2] || 'webgpu';
// --edge installs the actual .50 build over the new records and reopens
// the same private save in both directions. Run after fetching 047, 048 and 050.
const cliff = process.argv.includes('--cliff');
const edge = cliff || process.argv.includes('--edge');
const brink = join(ROOT, 'build/skybreak-051/skybreak.wasc');
const diamond = edge || process.argv.includes('--diamond');
const medals = join(ROOT, 'build/skybreak-050/skybreak.wasc');
const old = join(ROOT, 'build/skybreak-048/skybreak.wasc');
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
  copyFileSync(diamond ? old : source, path);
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
  if (diamond) {
    copyFileSync(edge ? medals : source, path);
    await run(async () => {
      await board();
      assert.equal(await read('jumpMedal'), 3);
      await play(232, pedal);
      await play(4, { ...pedal, west: true });
      await play(64, { ...pedal, up: true });
      await play(47, pedal);
      await play(17, { ...pedal, down: true });
      await play(65, pedal);
      assert.equal(await read('jumpFilm'), 1);
      assert.equal(await read('jumpMedal'), 4);
      assert.equal(await read('jumpBest'), 615);
      assert.equal(await read('jumpNew'), 1);
    });
    if (edge) {
      copyFileSync(cliff ? brink : source, path);
      await run(async () => {
        assert.equal(await read('bestEdge'), 0);
        assert.equal(await read('bestBalance'), 471);
        const tuck = { ...pedal, axes: { rt: 0.9 } };
        await play(56, { ...tuck, left: true });
        await play(21, { ...tuck, right: true });
        await play(2, { ...pedal, right: true });
        await play(46, pedal);
        assert.equal(await read('edgeRuns'), 1);
        assert.equal(await read('bestEdge'), 35);
      });
    }
    if (cliff) {
      copyFileSync(source, path);
      await run(async () => {
        assert.equal(await read('bestEdge'), 35);
        await board();
        assert.equal(await read('bestGap'), 0);
        assert.equal(await read('jumpMedal'), 4);
        const left = { ...pedal, left: true };
        // Hold out at The Plunge and return to the rut before touchdown.
        await play(185, pedal);
        await play(47, left);
        await play(4, { ...left, west: true });
        await play(36, left);
        await play(10, { ...pedal, right: true });
        await play(64, pedal);
        await play(17, { ...pedal, down: true });
        assert.equal(await read('gapPending'), 1);
        assert.equal(await read('bestGap'), 0);
        await play(41, pedal);
        assert.equal(await read('jumpFilm'), 1);
        assert.equal(await read('jumpResult'), 3);
        assert.equal(await read('jumpMedal'), 4);
        assert.equal(await read('jumpNew'), 0);
        assert.equal(await read('newGap'), 1);
        assert.equal(await read('bestGap'), 124);
      });
    }
    for (const [version, medal] of [
      [source, 4],
      ...(cliff ? [[brink, 4]] : []),
      ...(edge ? [[medals, 4]] : []),
      [old, 3],
      [source, 4],
    ]) {
      copyFileSync(version, path);
      await run(async () => {
        if (edge && (version === source || version === brink)) {
          assert.equal(await read('bestEdge'), 35);
          await tap('north');
          assert.equal(await read('bestEdge'), 0);
          await tap('north');
          assert.equal(await read('bestEdge'), 35);
        }
        await board();
        assert.equal(await read('jumpMedal'), medal);
        if (cliff && version === source) assert.equal(await read('bestGap'), 124);
        assert.equal(await read('jumpBest'), 615);
        await tap('north');
        if (cliff && version === source) assert.equal(await read('bestGap'), 0);
        assert.equal(await read('direct'), 1);
        assert.equal(await read('jumpMedal'), 0);
        await tap('north');
        assert.equal(await read('jumpMedal'), medal);
        await tap('right');
        assert.equal(await read('jumpMedal'), 0);
        await tap('left');
        assert.equal(await read('jumpMedal'), medal);
      });
    }
    if (cliff) console.log('12.4 m cliff gap intact after 0.51, 0.50, 0.48 and current cart.');
    if (edge) console.log('3.5 m edge record, 47.1 m manual and Diamond all survived 0.50 and 0.48 reloads.');
    console.log('6.15 m Diamond survives reload, reads as gold on 0.48, still Diamond after rollback.');
  }
} finally {
  rmSync(work, { recursive: true, force: true });
}
