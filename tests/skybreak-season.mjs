// Race a seven-round Cup with ordinary controller input. Reopen the cart
// on disk to check both the season and any pre-Cup personal best.
import assert from 'node:assert/strict';
import { checkWorld } from './lib/skybreak-frame.mjs';
import { copyFileSync, mkdirSync, mkdtempSync, readFileSync, rmSync } from 'node:fs';
import { join } from 'node:path';
import { ROOT, call, cartPath, openCart } from './lib/romdev.mjs';

const gpu = process.argv[2] || 'gl';
const upgrade = process.argv.includes('--upgrade');
const quick = process.argv.includes('--quick');
const game = 'skybreak';
const dir = join(ROOT, 'out/gate', game);
mkdirSync(dir, { recursive: true });
const original = cartPath(game);
const cache = mkdtempSync(join(dir, 'cup-save-'));
const scratch = join(cache, 'skybreak.wasc');
const read = tail => readFileSync(join(ROOT, 'tests/skybreak' + tail + '.inputs'), 'utf8').trim();
const stages = read('-cup').split(/\s+/);
const record = read('');
const count = quick ? 1 : stages.length;
const coast = read('-cup-coast');

async function power(stage) {
  const h = await openCart(game, { gpu, seed: null, tag: 'skybreak-cup' });
  const ride = async (frames, input = {}) => {
    await call('input', { op: 'set', ports: [input] }, h.session);
    await h.step(frames);
  };
  const tap = async input => {
    await ride(3, input);
    await ride(3);
  };
  const shot = async id => {
    const path = join(dir, 'season-' + id + '-' + gpu + '.png');
    await h.shot(path);
    checkWorld(path);
    const s = await h.state();
    console.log(id, ...['tick', 'phase', 'route', 'place', 'passes', 'cupBest', 'cupPoints',
      'cupRounds', 'cupPlace', 'cloudspireBest', 'ghostAvailable', 'ghostActive', 'newBest']
      .map(key => s['game.' + key]));
    return s;
  };
  async function play(inputs, cup) {
    let end = h.frame;
    const entries = Array.from(inputs.matchAll(/(.)\1*/g), ([run]) => {
      const frame = end;
      end += run.length;
      const buttons = ['south'];
      if (/[Ll]/.test(run)) buttons.push('left');
      if (/[Rr]/.test(run)) buttons.push('right');
      if (/[lr_]/.test(run)) buttons.push(cup ? 'down' : 'west');
      return { frame, until: end, buttons };
    });
    await h.timeline(entries, end);
  }
  const race = async (tape, cup) => {
    // The first pedal press selects the round. Start steering on the
    // following frame and keep the same held buttons between chunks.
    const line = '.' + tape;
    for (let i = 0; i < line.length; i += 960)
      await play(line.slice(i, i + 960), cup);
  };
  try {
    await ride(15);
    await tap({ south: true });
    if (stage === 'old') {
      await race(record, false);
      const s = await shot('old');
      assert.equal(s['game.phase'], 2);
      assert.equal(s['game.ghostAvailable'], 1);
      assert.equal(s['game.cloudspireBest'], record.length);
      return;
    }
    await tap({ down: true });
    await tap({ down: true });
    const start = await shot(stage);
    assert.equal(start['game.mode'], 3);
    assert.equal(start['game.cupRounds'], stage === 'reload' ? count : 0);
    assert.equal(start['game.cloudspireBest'], upgrade ? record.length : 0);
    if (stage === 'reload') {
      assert.equal(start['game.cupBest'], stages[0].length);
      assert.equal(start['game.cupPoints'], count * 10);
      assert.equal(start['game.cupPlace'], 1);
      await tap({ up: true });
      await tap({ up: true });
      await ride(27, { south: true });
      const s = await shot('race');
      assert.equal(s['game.mode'], 0);
      assert.equal(s['game.cup'], 0);
      assert.equal(s['game.ghostActive'], +upgrade);
      return;
    }
    await ride(142, { south: true, left: true });
    const lost = await shot('fall');
    assert.equal(lost['game.phase'], 4);
    assert.equal(lost['game.cupRounds'], 0);
    await ride(4);
    if (quick) {
      await race(coast, true);
      const s = await shot('bronze');
      assert.equal(s['game.phase'], 3);
      assert.equal(s['game.tick'], coast.length);
      assert.equal(s['game.place'], 3);
      assert.equal(s['game.cupPoints'], 3);
      assert.equal(s['game.cupRounds'], 1);
      await ride(4);
    }
    for (let k = 0; k < count; k++) {
      await race(stages[k], true);
      const s = await shot('round-' + k);
      assert.equal(s['game.route'], k);
      assert.equal(s['game.phase'], 2);
      assert.equal(s['game.tick'], stages[k].length);
      assert.equal(s['game.cupBest'], stages[k].length);
      assert.equal(s['game.place'], 1);
      assert.equal(s['game.newBest'], 1);
      assert.equal(s['game.cupPoints'], 10 * (k + 1));
      assert.equal(s['game.cupRounds'], k + 1);
      assert.equal(s['game.cupPlace'], 1);
      assert.equal(s['game.ghostActive'], 0);
      assert.equal(s['game.cloudspireBest'], upgrade ? record.length : 0);
      if (quick) {
        await ride(4);
        await race(coast, true);
        const late = await shot('late');
        assert.equal(late['game.cupBest'], stages[k].length);
        assert.equal(late['game.newBest'], 0);
        assert.equal(late['game.cupRounds'], 1);
        assert.equal(late['game.cupPoints'], 10);
      }
      if (k + 1 < count) {
        await tap({ west: true });
        const next = await h.state();
        assert.equal(next['game.phase'], 0);
        assert.equal(next['game.route'], k + 1);
        assert.equal(next['game.cup'], 1);
        assert.equal(next['game.cupBest'], 0);
      }
    }
  } finally {
    await h.close();
  }
}

try {
  process.env.GROUNDSWELL_CART_DIR = cache;
  if (upgrade) {
    copyFileSync(join(ROOT, 'build/skybreak-before-cup/skybreak.wasc'), scratch);
    await power('old');
  }
  copyFileSync(original, scratch);
  await power('start');
  await power('reload');
} finally {
  rmSync(cache, { recursive: true, force: true });
}
