// Save to a throwaway copy of the cart, then actually unload the game.
// With --crown, chase a six-pass record from the conventional racing line.
import assert from 'node:assert/strict';
import { copyFileSync, mkdirSync, mkdtempSync, readFileSync, rmSync } from 'node:fs';
import { join } from 'node:path';
import { ROOT, call, cartPath, openCart } from './lib/romdev.mjs';

const gpu = process.argv[2] || 'gl';
const full = process.argv.includes('--full');
const crown = full || process.argv.includes('--crown');
const upgrade = process.argv.includes('--upgrade');
const film = process.argv.includes('--video');
const name = 'ghost-' + (crown ? 'crown' : 'cloud') + '-' + gpu;
const game = 'skybreak';
const dir = join(ROOT, 'out/gate/skybreak');
mkdirSync(dir, { recursive: true });
const original = cartPath(game);
const cache = mkdtempSync(join(dir, 'save-'));
const scratch = join(cache, 'skybreak.wasc');
const tape = tail => '.' + readFileSync(join(ROOT, 'tests/skybreak' + tail + '.inputs'), 'utf8').trim();
const record = tape(full ? '-leader' : crown ? '-crown-outside' : '');
const clock = crown ? 'game.crownBest' : 'game.cloudspireBest';
const segments = line => Array.from(line.matchAll(/(.)\1*/g), ([run]) => ({
  frames: run.length,
  input: { ports: [{ south: true, left: /[Ll]/.test(run), right: /[Rr]/.test(run), west: /[lr_]/.test(run) }] },
}));

async function power(stage) {
  const fresh = stage !== 'loaded';
  const old = stage === 'old';
  const convert = stage === 'upgrade';
  const h = await openCart(game, { gpu, seed: null, tag: 'skybreak-ghost' });
  async function move(frames, input = {}) {
    await call('input', { op: 'set', ports: [input] }, h.session);
    await h.step(frames);
  }
  async function tap(input) {
    await move(3, input);
    await move(3);
  }
  async function shot(id) {
    const s = await h.state();
    console.log(id, ...['tick', 'phase', 'ghostAvailable', 'ghostActive', 'ghostVisible', 'distance',
      'ghostDistance', 'ghostX', 'delta', 'ghostTime'].map(k => s['game.' + k]));
    await h.shot(join(dir, name + '-' + id + '.png'));
    return s;
  }
  async function race(line) {
    let next = h.frame;
    const actions = segments(line).map(({ frames, input }) => {
      const frame = next;
      next += frames;
      const buttons = Object.keys(input.ports[0]).filter(k => input.ports[0][k]);
      return { frame, until: next, buttons };
    });
    await h.timeline(actions, next);
  }
  try {
    await move(15);
    await tap({ south: true });
    if (crown) await tap({ left: true });
    const start = await shot(stage);
    assert.equal(start[clock], fresh && !convert ? 0 : record.length - 1);
    if (!old) assert.equal(start['game.ghostAvailable'], fresh ? 0 : 1);
    if (fresh) {
      let from = 0;
      while (from < record.length) {
        const end = Math.min(from + 960, record.length);
        await race(record.slice(from, end));
        from = end;
      }
      const finished = await shot(old ? 'old-finish' : 'finish');
      assert.equal(finished['game.phase'], 2);
      assert.equal(finished[clock], record.length - 1);
      if (old) return;
      assert.equal(finished['game.newBest'], convert ? 0 : 1);
      assert.equal(finished['game.ghostAvailable'], 1);
      assert.equal(finished['game.ghostActive'], 0);
      return;
    }
    await tap({ north: true });
    await move(9, { south: true });
    assert.equal((await h.state())['game.ghostActive'], 0);
    await tap({ east: true });
    await tap({ north: true });
    if (full) {
      // Keep every steering and jump input intact through the camera
      // changes. The first pass took gates 3 and 9. Try 6, 9, 15, 21
      // and 28 this time and compare the two saved finishes.
      const rematch = tape('-rematch');
      const run = rematch + '.'.repeat(106);
      const cuts = [0, 343, 721, 1226, 1899, 2445, 2800, 3284, run.length];
      const hud = [false, true, true, false, true, false, false, true];
      await tap({ l: true });
      for (let i = 0; i < hud.length; i++) {
        const part = run.slice(cuts[i], cuts[i + 1]);
        const lead = segments(part.slice(0, 3));
        if (i) for (const action of lead) {
          action.input.ports[0].r = true;
          action.input.ports[0].l = hud[i - 1] !== hud[i];
        }
        await call('frame', { op: 'video', frames: part.length,
          steps: [...lead, ...segments(part.slice(3))],
          path: join(dir, 'personal-run-' + gpu + '-' + i + '.mp4') }, h.session);
        const s = await h.state();
        console.log('segment', i, s['game.tick'], s['game.delta'], s['game.ghostTime'], s[clock]);
        assert.equal(s['game.ghostTime'], record.length - 1);
        assert.equal(s['game.camera'], i % 3);
        assert.equal(s['game.hidden'], hud[i] ? 0 : 1);
        if (i + 1 < hud.length) {
          assert.equal(s['game.phase'], 1);
          assert.equal(s['game.tick'], cuts[i + 1] - 1);
          if (i === 1) assert.ok(s['game.delta'] > .2);
        } else {
          assert.equal(s['game.phase'], 2);
          assert.equal(s['game.newBest'], 1);
          assert.equal(s[clock], rematch.length - 1);
          assert.equal(s['game.outsideGates'], 5);
          assert.equal(s['game.gates'], 31);
          assert.equal(s['game.cleared'], 14);
          assert.ok(s['game.delta'] < -.8);
        }
      }
      return;
    }
    await tap({ r: true });
    if (crown) {
      const run = tape('-crown');
      await race(run.slice(0, 346));
      const same = await shot('together');
      assert.equal(same['game.ghostVisible'], 0);
      if (film) {
        const part = run.slice(346, 934);
        await call('frame', { op: 'video', frames: part.length, steps: segments(part),
          path: join(dir, name + '.mp4') }, h.session);
        const after = await h.state();
        assert.equal(after['game.tick'], 933);
        assert.ok(after['game.delta'] > .2);
      } else {
        let from = 346;
        for (const end of [401, 437, 462, 478, 488, 532, 583, 619, 659, 755, 896]) {
          await race(run.slice(from, end));
          from = end;
          const s = await shot(end - 1);
          assert.equal(s['game.phase'], 1);
          assert.equal(s['game.ghostActive'], 1);
          assert.equal(s['game.ghostTime'], record.length - 1);
          if (end === 478) {
            assert.equal(s['game.ghostVisible'], 1);
            assert.ok(s['game.ghostX'] < -3);
          }
          if (end === 896) assert.ok(s['game.delta'] > .2);
        }
      }
    } else {
      await move(46, { south: true });
      const same = await shot('together');
      assert.equal(same['game.ghostVisible'], 0);
      await move(24, { north: true });
      await move(31, { south: true });
      const chase = await shot('chase');
      assert.equal(chase['game.ghostActive'], 1);
      assert.equal(chase['game.ghostVisible'], 1);
      assert.ok(chase['game.ghostDistance'] > chase['game.distance'] + 2);
      assert.ok(chase['game.delta'] > .1);
      await move(155, { south: true });
      const crash = await shot('failure');
      assert.equal(crash['game.phase'], 4);
      assert.equal(crash['game.ghostVisible'], 0);
      assert.equal(crash[clock], record.length - 1);
    }
  } finally {
    await h.close();
  }
}

try {
  process.env.GROUNDSWELL_CART_DIR = cache;
  if (upgrade) {
    copyFileSync(join(ROOT, 'build/skybreak-previous/skybreak.wasc'), scratch);
    await power('old');
  }
  copyFileSync(original, scratch);
  await power(upgrade ? 'upgrade' : 'first');
  await power('loaded');
} finally {
  rmSync(cache, { recursive: true, force: true });
}
