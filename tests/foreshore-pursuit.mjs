import assert from 'node:assert/strict';
import { mkdirSync } from 'node:fs';
import { call, openCart, ROOT } from './lib/romdev.mjs';
import { controls, rideTo } from './foreshore-trace.mjs';

const dir = ROOT + '/out/gate/foreshore';
mkdirSync(dir, { recursive: true });
const hosts = process.argv.slice(2).filter((name) => !name.startsWith('--'));
const gallery = process.argv.includes('--gallery');
const samples = [
  700, 719, 720, 721, 722, 723, 724, 725, 726, 727, 728, 750, 775, 795, 810, 825, 851, 937, 1493, 1510, 1530,
  1640, 2042, 2058, 2073, 2125, 2588, 2714,
];
const live = new Set([
  720, 750, 775, 795, 810, 825, 851, 937, 1493, 1510, 1530, 1640, 2042, 2058, 2073, 2125, 2588,
]);
const rail = new Set([750, 795, 825, 937, 1510, 1640, 2042, 2058, 2073, 2588]);

// A real race with three overtakes, two re-passes and hand-down
// slides on both sides. Compare the replay with those exact ticks.
for (const gpu of hosts.length ? hosts : ['webgpu', 'gl']) {
  const h = await openCart('foreshore', { gpu, seed: 12, tag: 'foreshore-pursuit' });
  const play = async (frames, buttons = {}) => {
    await call('input', { op: 'set', ports: [buttons] }, h.session);
    await h.step(frames);
  };
  const shot = (name) => h.shot(dir + '/' + name + '-' + gpu + '.png');
  const log = new Map();
  try {
    await play(15);
    await play(1, { south: true });
    let tick = 0,
      prior;
    for (const goal of samples) {
      tick = await rideTo(h, controls, tick, goal);
      const s = await h.state();
      assert.equal(s['game.ticks'], goal);
      assert.equal(s['game.phase'], tick === 2714 ? 2 : 1);
      const left = s['game.rivalX'] - s['game.x'];
      const ahead = s['game.rival'] - s['game.distance'];
      const blue = s['game.rivalSlide'],
        marks = s['game.rivalMarks'];
      const gain = s['game.rivalGain'],
        pan = s['game.rivalPan'];
      console.log(
        gpu,
        tick,
        ahead.toFixed(2),
        left.toFixed(2),
        blue.toFixed(2),
        marks,
        pan.toFixed(2),
        gain.toFixed(2),
      );
      assert(Math.hypot(ahead, left) > 0.83);
      assert(s['game.wheelGap'] < 0.001);
      assert(s['game.handGap'] < 0.0005, 'loaded hand slid above the crown');
      if (prior && prior['game.ticks'] === tick - 1) {
        const step = s['game.rivalX'] - prior['game.rivalX'];
        assert(Math.abs(step) < 0.0841 && Math.abs(60 * step - s['game.rivalVx']) < 0.001);
        assert(Math.abs(s['game.rivalYaw'] - prior['game.rivalYaw']) < 0.01);
        assert(s['game.rivalRolling'] > prior['game.rivalRolling']);
      }
      if (tick < 2714) {
        assert(gain > 0.32 && gain < 1);
        if (Math.abs(left) > 0.36) assert(left * pan > 0);
      } else {
        console.log(gpu, 'puck lift and residual gap', s['game.handAdjust'], s['game.handGap']);
        assert(s['game.handAdjust'] > 0.0004 && s['game.handAdjust'] < 0.039);
        assert.equal(gain, 0);
        assert.equal(s['game.points'], 4850);
      }
      if (tick >= 719 && tick <= 728) {
        assert(left > 0.8 && left < 1.3);
        assert(s['game.rivalTuck'] > 0.88);
        assert.equal(marks, 0);
      }
      if ([810, 1510, 2058, 2073].includes(tick)) {
        assert(blue > 0.91 && marks > 10);
        assert(s['game.rivalTuck'] < 0.12);
        assert(s['game.marks'] > 3 && s['game.grit'] > 0);
      }
      if (tick === 2058) assert(s['game.rivalLean'] < -0.73 && s['game.plant'] < -0.8);
      if (tick === 810) assert(s['game.rivalLean'] > 0.54 && s['game.plant'] > 0.8);
      if (tick === 937 || tick === 2125) assert.equal(marks, 0);
      if (tick === 2588) assert(s['game.rivalTuck'] > 0.91 && s['game.rivalLean'] < 0.47);
      prior = s;
      log.set(tick, s);
      if (gallery ? live.has(tick) : [750, 810, 2058, 2588].includes(tick)) await shot('duel' + tick);
    }
    await play(1, { west: true });
    await play(1, { up: true });
    tick = 1;
    for (const goal of rail) {
      await play(goal - tick);
      tick = goal;
      const s = await h.state(),
        live = log.get(tick);
      assert.equal(s['game.reviewTicks'], tick);
      assert.equal(s['game.reviewCamera'], 3);
      for (const key of ['RivalX', 'RivalSlide', 'RivalRolling'])
        assert.equal(s['game.review' + key], live['game.r' + key.slice(1)], key + ' at ' + tick);
      assert.equal(s['game.rivalMarks'], live['game.rivalMarks']);
      if (gallery || [750, 825, 1510].includes(tick)) await shot('pair' + tick);
    }
    await play(1, { south: true });
    assert.equal((await h.state())['game.rivalGain'], 0);
    await play(1, { east: true });
    await play(1, { south: true });
    const fresh = await h.state();
    assert.equal(fresh['game.ticks'], 0);
    assert.equal(fresh['game.rivalMarks'], 0);
    assert.equal(fresh['game.rivalSlide'], 0);
    // Hold the old hand down while reversing the stick, release for
    // one tick and press again. The opposite slide passes through
    // centre. Cruise must keep the rival and both audio voices out.
    await play(1, { east: true });
    await play(1, { left: true });
    await play(1, { south: true });
    await play(24, { right: true, south: true, west: true });
    await play(6, { left: true, south: true, west: true });
    assert((await h.state())['game.plant'] > 0.98);
    await play(1, { left: true, south: true });
    await play(9, { left: true, south: true, west: true });
    const halfway = await h.state();
    assert.equal(halfway['game.mode'], 2);
    assert(Math.abs(halfway['game.plant']) < 0.18);
    assert.equal(halfway['game.rivalGain'], 0);
    await play(16, { left: true, south: true, west: true });
    const other = await h.state();
    assert(other['game.plant'] < -0.89);
    assert.equal(other['game.rivalMarks'], 0);
    assert.equal(other['game.rivalGain'], 0);
  } finally {
    await h.close();
  }
}
