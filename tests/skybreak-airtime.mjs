// Complete a 31-gate race with all fourteen flips. Cross the first
// jump again after a power cycle, this time watching the saved bike.
import assert from 'node:assert/strict';
import { copyFileSync, mkdirSync, mkdtempSync, readFileSync, rmSync } from 'node:fs';
import { join } from 'node:path';
import { call, cartPath, openCart, ROOT } from './lib/romdev.mjs';
import { checkWorld } from './lib/skybreak-frame.mjs';

const dir = join(ROOT, 'out/gate/skybreak');
mkdirSync(dir, { recursive: true });
const gpu = process.argv[2] || 'gl';
const flag = key => process.argv.includes('--' + key);
const tape = name => '.' + readFileSync(join(ROOT, 'tests/skybreak-' + name + '.inputs'), 'utf8').trim();
const run = tape('flips');
const apex = [...run.matchAll(/[678]/g)].map(m => m.index + 18);
assert.equal(apex.length, 14);
const inputs = sequence => Array.from(sequence.matchAll(/(.)\1*/g), ([part]) => {
  const k = 'L.Rl_r678abc123'.indexOf(part[0]);
  assert.ok(k >= 0);
  const act = Math.floor(k / 3);
  return { frames: part.length, input: { ports: [{ south: true, left: k % 3 === 0, right: k % 3 === 2,
    up: act === 2 || act === 3, west: act === 1 || act === 2, down: act === 4 }] } };
});
const original = cartPath('skybreak');
let oldTime;
const cache = mkdtempSync(join(dir, 'flip-save-'));
const scratch = join(cache, 'skybreak.wasc');
async function power(stage) {
  const h = await openCart('skybreak', { gpu, seed: null, tag: 'skybreak-flips' });
  const play = async (frames, buttons = {}) => {
    await call('input', { op: 'set', ports: [buttons] }, h.session);
    await h.step(frames);
  };
  const tap = async key => {
    await play(3, { [key]: true });
    await play(3);
  };
  const shot = async name => {
    const path = join(dir, 'flight-' + name + '-' + gpu + '.png');
    await h.shot(path);
    checkWorld(path);
    const s = await h.state();
    console.log(name, ...['tick', 'phase', 'camera', 'flip', 'spot', 'flips', 'gates', 'cleared', 'crownBest',
      'ghostActive', 'ghostVisible', 'ghostFlip', 'replay', 'hidden'].map(k => s['game.' + k]));
    return s;
  };
  const race = async sequence => {
    let end = h.frame;
    const entries = inputs(sequence).map(({ frames, input }) => {
      const frame = end;
      end += frames;
      const buttons = Object.keys(input.ports[0]).filter(k => input.ports[0][k]);
      return { frame, until: end, buttons };
    });
    await h.timeline(entries, end);
  };
  try {
    await play(15);
    await tap('south');
    await tap('left');
    if (stage === 'old') {
      await tap('up');
      await tap('up');
      // Miss every gate. The recorded sprint still survives two upgrades.
      await play(440, { south: true });
      await play(598, { south: true });
      const saved = await h.state();
      assert.equal(saved['game.phase'], 2);
      assert.equal(saved['game.sprintMedal'], 1);
      assert.equal(saved['game.sprintTime'], saved['game.tick'] + 150);
      return saved['game.sprintBest'];
    }
    if (flag('upgrade')) {
      for (let i = 0; i < 3; i++) await tap('up');
      const s = await h.state();
      assert.equal(s['game.sprintBest'], oldTime);
      assert.equal(s['game.sprintTotal'], 1);
      for (let i = 0; i < 3; i++) await tap('down');
      assert.equal((await h.state())['game.mode'], 0);
    }
    if (stage === 'saved') {
      const s = await h.state();
      assert.equal(s['game.crownBest'], run.length - 1);
      assert.equal(s['game.ghostAvailable'], 1);
      await tap('r');
      await play(1, { south: true });
      await play(19, { north: true });
      await play(apex[0] - 20, { south: true });
      const ghost = await shot('ghost');
      assert.equal(ghost['game.ghostVisible'], 1);
      assert.ok(ghost['game.ghostFlip'] > .42 && ghost['game.ghostFlip'] < .58);
      return;
    }
    if (!flag('hud')) await tap('l');
    if (flag('clip')) {
      // Start the recording on the high meadow. Ride across two
      // consecutive cuts. Enter the replay straight after the second
      // landing, rewind, then track it from the opposite bank.
      const from = 448, to = 825;
      const hold = (frames, buttons = {}) => ({ frames, input: { ports: [buttons] } });
      await race(run.slice(0, from));
      await shot('approach');
      const steps = [
        ...inputs(run.slice(from, to)),
        hold(24, { l: true }), hold(5), hold(54, { north: true }),
        hold(3), hold(2, { r: true, l: true }), hold(4),
        hold(2, { west: true, right: true }), hold(22, { right: true }),
        hold(108), hold(42, { left: true }), hold(45),
        hold(3, { south: true }), hold(2), ...inputs(run.slice(to + 25, to + 97)),
      ];
      await call('frame', { op: 'video', frames: steps.reduce((n, part) => n + part.frames, 0),
        steps, path: join(dir, 'flight-line-' + gpu + '.mp4') }, h.session);
      const end = await shot('live');
      assert.equal(end['game.replay'], 0);
      assert.equal(end['game.camera'], 0);
      assert.equal(end['game.phase'], 1);
      assert.equal(end['game.flips'], 3);
      return;
    }
    let at = 0;
    for (let i = 0; i < apex.length; ++i) {
      await race(run.slice(at, apex[i]));
      at = apex[i];
      const s = await shot('jump-' + i);
      assert.equal(s['game.tick'], at - 1);
      assert.equal(s['game.camera'], 0);
      assert.equal(s['game.flips'], i);
      assert.equal(s['game.flip'], 37);
      assert.equal(s['game.spot'], 0);
    }
    await race(run.slice(at));
    const finish = await shot('finish');
    assert.equal(finish['game.phase'], 2);
    assert.equal(finish['game.gates'], 31);
    assert.equal(finish['game.cleared'], 14);
    assert.equal(finish['game.flips'], 14);
    assert.equal(finish['game.crownBest'], run.length - 1);
  } finally {
    await h.close();
  }
}
try {
  process.env.GROUNDSWELL_CART_DIR = cache;
  if (flag('upgrade')) {
    copyFileSync(join(ROOT, 'build/skybreak-before-flips/skybreak.wasc'), scratch);
    oldTime = await power('old');
    assert.ok(oldTime > 0);
  }
  copyFileSync(original, scratch);
  await power('race');
  if (!flag('clip')) await power('saved');
} finally {
  rmSync(cache, { recursive: true, force: true });
}
