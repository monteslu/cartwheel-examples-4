// Every sprint starts in the actual selector. Use an isolated save and
// verify that beating the gold bike survives a power cycle.
import assert from 'node:assert/strict';
import { copyFileSync, mkdirSync, mkdtempSync, readFileSync, rmSync } from 'node:fs';
import { join } from 'node:path';
import { ROOT, call, cartPath, openCart } from './lib/romdev.mjs';
import { checkWorld, checkSprintCover } from './lib/skybreak-frame.mjs';

const flag = name => process.argv.includes('--' + name);
const gpu = process.argv[2] || 'gl';
const dir = join(ROOT, 'out/gate/skybreak');
mkdirSync(dir, { recursive: true });
const original = cartPath('skybreak');
const upgrade = flag('upgrade');
const full = flag('all');
const crown = !full && flag('crown');
const reel = flag('reel');
const video = flag('video') || reel;
const podium = flag('podium');
const survey = flag('survey');
const pace = flag('pace');
const read = id => readFileSync(join(ROOT, 'tests/skybreak-' + id + '.inputs'), 'utf8').trim().split(/\s+/);
const runs = read('sprints');
const cup = read('cup')[0];
const count = full ? 28 : flag('mountain') ? 4 : 1;
if (reel) assert.ok(crown && count === 1 && !podium, 'Use --crown --reel by itself');
if (pace) assert.ok(crown && count === 1 && !video, 'Use --crown --pace on the first section');
const cache = mkdtempSync(join(dir, 'sprint-save-'));
const scratch = join(cache, 'skybreak.wasc');
const start = crown ? 24 : 0;
const steps = tape => Array.from(tape.matchAll(/(.)\1*/g), ([run]) => ({
  frames: run.length,
  input: { ports: [{ south: true, left: /[Ll]/.test(run), right: /[Rr]/.test(run), down: /[lr_]/.test(run) }] },
}));
async function drive(stage) {
  const h = await openCart('skybreak', { gpu, seed: null, tag: 'skybreak-sprint' });
  const play = async (frames, buttons = {}) => {
    await call('input', { op: 'set', ports: [buttons] }, h.session);
    await h.step(frames);
  };
  const tap = async key => {
    await play(3, { [key]: true });
    await play(3);
  };
  const shot = async (id, keep = true) => {
    if (keep) {
      const path = join(dir, 'sprint-' + id + '-' + gpu + '.png');
      await h.shot(path);
      checkWorld(path);
      if (['start-24', 'air-24', 'arch-24'].includes(id)) checkSprintCover(path, id.split('-')[0]);
    }
    const s = await h.state();
    console.log(id, ...['tick', 'phase', 'route', 'sprint', 'gates', 'cleared', 'sprintGoal', 'sprintTime',
      'sprintBest', 'sprintTotal', 'sprintMedal', 'newBest', 'ghostVisible'].map(key => s['game.' + key]));
    return s;
  };
  const ride = async tape => {
    let end = h.frame;
    const entries = steps(tape).map(({ frames, input }) => {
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
    if (stage === 'old') {
      await tap('down');
      await tap('down');
      const tape = '.' + cup;
      for (let i = 0; i < tape.length; i += 750) await ride(tape.slice(i, i + 750));
      assert.equal((await shot('prior-cup'))['game.cupBest'], cup.length);
      return;
    }
    for (let i = 0; i < 3; i++) await tap('up');
    if (crown) await tap('left');
    await tap('r');
    const menu = await shot(stage + '-' + start);
    assert.equal(menu['game.mode'], 4);
    assert.equal(menu['game.route'], start / 4);
    assert.equal(menu['game.sprint'], 1);
    assert.equal(menu['game.sprintTotal'], stage === 'reload' ? count : 0);
    assert.equal(menu['game.sprintBest'], stage === 'reload' ? runs[start].length : 0);
    assert.equal(menu['game.ghostAvailable'], 0);
    assert.equal(menu['game.cupRounds'], +upgrade);
    if (stage === 'reload') {
      for (let i = 1; i < Math.min(count, 4); i++) {
        await tap('north');
        const again = await shot('reload-' + (start + i), i === 3);
        assert.equal(again['game.sprintBest'], runs[start + i].length);
      }
      if (pace) {
        // Stay on the centre line, letting the gold bike pull away.
        // Check the live penalty separately from the slower rolling time.
        await play(149, { south: true });
        const behind = await shot('pace-24');
        assert.equal(behind['game.ghostVisible'], 1);
        assert.ok(behind['game.delta'] > .5);
        assert.equal(behind['game.sprintTime'] - behind['game.tick'], 30);
        await play(480, { south: true });
        await play(385, { south: true });
        const bronze = await shot('bronze-24');
        assert.equal(bronze['game.phase'], 2);
        assert.equal(bronze['game.gates'], 0);
        assert.equal(bronze['game.sprintTime'] - bronze['game.tick'], 150);
        assert.equal(bronze['game.sprintMedal'], 1);
        assert.equal(bronze['game.sprintBest'], runs[start].length);
        assert.equal(bronze['game.newBest'], 0);
        await tap('east');
        assert.equal((await h.state())['game.phase'], 0);
      }
      await tap('up');
      if (crown) await tap('right');
      const returned = await shot('returned', false);
      assert.equal(returned['game.sprint'], 0);
      assert.equal(returned['game.cupBest'], upgrade ? cup.length : 0);
      return;
    }
    if (!video) {
      for (let i = 1; i <= 4; ++i) {
        await tap('north');
        const next = await shot('choose-' + start + '-' + i, i === 3);
        assert.equal(next['game.sprint'], 1 + i % 4);
        assert.equal(next['game.tick'], 0);
      }
      await play(130, { south: true, left: true });
      const lost = await shot('fall-' + start);
      assert.equal(lost['game.phase'], 4);
      assert.equal(lost['game.sprintBest'], 0);
      await play(5);
    }
    for (let i = start; i < start + count; i++) {
      const tape = '.' + runs[i];
      if (reel) {
        // Real button edges in a single continuous capture. The first
        // angle includes times. Hide them for the two other lenses.
        const hold = (frames, buttons = {}) => ({ frames, input: { ports: [buttons] } });
        const rideIn = tape.slice(0, -158);
        await ride(rideIn);
        const input = [...steps(tape.slice(rideIn.length)), hold(112), hold(3, { r: true, l: true }),
          hold(72), hold(3, { r: true }), hold(88), hold(3, { r: true }), hold(79),
          hold(3, { l: true }), hold(81)];
        await call('frame', {
          op: 'video', frames: input.reduce((n, part) => n + part.frames, 0), steps: input,
          path: join(dir, 'finish-line-' + gpu + '.mp4'),
        }, h.session);
        const state = await shot('ride-out-' + i);
        assert.equal(state['game.finishShot'], 0);
        assert.equal(state['game.finishHidden'], 0);
        assert.equal(state['game.podiumTime'], 444);
        assert.equal(state['game.camera'], 1);
      } else if (video) {
        await call('frame', { op: 'video', frames: tape.length + 146,
          steps: [{ frames: 66, input: { ports: [{}] } }, ...steps(tape), { frames: 80, input: { ports: [{}] } }],
          path: join(dir, 'sprint-' + i + '-' + gpu + '.mp4') }, h.session);
      } else if (i % 4 === 0) {
        await ride(tape.slice(0, 98));
        const air = await shot('air-' + i);
        assert.equal(air['game.tick'], 97);
        assert.equal(air['game.ghostActive'], 1);
        await ride(tape.slice(98, -33));
        await shot('arch-' + i);
        await ride(tape.slice(-33));
      } else await ride(tape);
      const finish = await shot('finish-' + i, !full || survey || i % 4 === 0 || i === 27);
      assert.equal(finish['game.route'], Math.floor(i / 4));
      assert.equal(finish['game.sprint'], 1 + i % 4);
      assert.equal(finish['game.phase'], 2);
      assert.equal(finish['game.tick'], runs[i].length);
      assert.equal(finish['game.gates'], 5);
      assert.ok(finish['game.cleared'] > 0);
      assert.equal(finish['game.sprintTime'], runs[i].length);
      assert.equal(finish['game.sprintBest'], runs[i].length);
      assert.ok(finish['game.sprintGoal'] > runs[i].length);
      assert.equal(finish['game.sprintMedal'], 3);
      assert.equal(finish['game.newBest'], 1);
      assert.equal(finish['game.sprintTotal'], i - start + 1);
      if (survey && i % 4 === 0) {
        await play(322);
        const s = await shot('coast-' + i);
        assert.equal(s['game.tick'], finish['game.tick']);
        assert.equal(s['game.podiumTime'], 322);
        assert.equal(s['game.sprintTotal'], finish['game.sprintTotal']);
      }
      if (podium) {
        await play(78);
        const settled = await shot('roll-' + i);
        assert.equal(settled['game.tick'], finish['game.tick']);
        assert.equal(settled['game.finishShot'], 0);
        assert.ok(settled['game.podiumTime'] >= 78);
        for (const view of [1, 2, 0]) {
          await tap('r');
          const s = await shot('look-' + i + '-' + view);
          assert.equal(s['game.finishShot'], view);
          assert.equal(s['game.camera'], finish['game.camera']);
          assert.equal(s['game.tick'], finish['game.tick']);
        }
        await tap('l');
        await play(224);
        const plain = await shot('plain-' + i);
        assert.equal(plain['game.finishHidden'], 1);
        assert.equal(plain['game.hidden'], finish['game.hidden']);
        await tap('l');
        await play(25, { l: true });
        const replay = await shot('review-' + i);
        assert.equal(replay['game.replay'], 1);
        assert.ok(replay['game.tick'] < finish['game.tick']);
        await tap('south');
        const restored = await shot('restore-' + i);
        assert.equal(restored['game.replay'], 0);
        assert.equal(restored['game.finishHidden'], 0);
        for (const key of ['tick', 'camera', 'phase', 'distance', 'gates', 'sprintTime', 'sprintBest', 'sprintTotal', 'newBest'])
          assert.equal(restored['game.' + key], finish['game.' + key], key);
      }
      if (i + 1 < start + count) {
        await tap('west');
        assert.equal((await h.state())['game.phase'], 0);
      }
    }
  } finally {
    await h.close();
  }
}
try {
  process.env.GROUNDSWELL_CART_DIR = cache;
  if (upgrade) {
    copyFileSync(join(ROOT, 'build/skybreak-before-sprints/skybreak.wasc'), scratch);
    await drive('old');
  }
  copyFileSync(original, scratch);
  await drive('start');
  await drive('reload');
} finally {
  rmSync(cache, { recursive: true, force: true });
}
