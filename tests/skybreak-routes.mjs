// Enter each mode through the visible selector. While the riding guide
// is open, unrelated inputs must never start a race or change a course.
import assert from 'node:assert/strict';
import { mkdirSync } from 'node:fs';
import { ROOT, call, openCart } from './lib/romdev.mjs';
import { checkWorld } from './lib/skybreak-frame.mjs';

const backend = process.argv[2] || 'gl';
const quick = process.argv.includes('--quick');
const dir = ROOT + '/out/gate/skybreak';
mkdirSync(dir, { recursive: true });
const h = await openCart('skybreak', { gpu: backend, seed: 42, tag: 'skybreak-select' });
const play = async (ticks, input = {}) => {
  await call('input', { op: 'set', ports: [input] }, h.session);
  await h.step(ticks);
};
const tap = async key => {
  await play(3, { [key]: true });
  await play(3);
};
async function look(name, course, mode, guide = 0, lens = 0, hidden = 0, phase = 0) {
  const path = dir + '/route-' + name + '-' + backend + '.png';
  await h.shot(path);
  const state = await h.state();
  const actual = ['route', 'mode', 'guide', 'camera', 'hidden', 'phase'].map(k => state['game.' + k]);
  console.log(name, ...actual);
  assert.deepEqual(actual, [course, mode, guide, lens, hidden, phase]);
  if (!guide) checkWorld(path);
}
try {
  await play(15);
  await look('title', 0, 0);
  await tap('south');
  await look('race', 0, 0);
  await tap('west');
  await look('guide', 0, 0, 1);
  await play(4, { up: true, right: true, l: true, r: true });
  await play(3);
  await tap('east');
  await look('return', 0, 0);
  await tap('up');
  await look('flow', 0, 2);
  await tap('down');
  await tap('down');
  await look('freeride', 0, 1);
  await tap('down');
  await tap('left');
  await look('cup', 6, 3);
  if (process.argv.includes('--relight')) {
    // Keep the same heap across changes to the city plan, shadows,
    // route, washouts and time of day. Include a full return to Trail.
    for (let i = 0; i < 4; ++i) {
      await tap('west');
      await tap('right');
      await tap('right');
      await tap('left');
      await tap('down');
      await tap('down');
      await look('relight-' + i, 6, 5);
      const s = await h.state();
      console.log('City', i, s['game.cityUnique'], s['game.cityCorners'], s['game.memoryPages']);
      assert.equal(s['game.sunset'], i % 2);
      assert.ok(s['game.cityUnique'] > 0 && s['game.cityUnique'] < s['game.cityCorners']);
      assert.ok(s['game.memoryPages'] > 0 && s['game.memoryPages'] < 16384);
      await play(95, { south: true });
      await tap('east');
      await tap('up');
      await tap('up');
      await look('reload-' + i, 6, 3);
    }
  }
  if (!quick) {
    for (let i = 5; i > 0; i--) {
      await tap('left');
      await look('course-' + i, i, 3);
    }
    await tap('left');
    await tap('left');
  }
  await tap('west');
  await tap('south');
  await tap('l');
  await tap('r');
  await look('shoulder', 6, 3, 0, 1, 1);
  await tap('r');
  await look('chase', 6, 3, 0, 2, 1);
  await play(22, { south: true });
  await look('start', 6, 3, 0, 2, 1, 1);
  await tap('east');
  await tap('l');
  await tap('r');
  await tap('up');
  await look('freeride-again', 6, 1);
  await tap('east');
  assert.equal((await h.state())['shell.screen'], 1);
} finally {
  await h.close();
}
