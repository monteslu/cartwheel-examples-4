// Exercise the real seed-42 opening with starting mana. The slope reaches
// the founding home, whose slot a new settlement can reuse before we dig.
import { mkdirSync } from 'node:fs';
import assert from 'node:assert/strict';
import { openCart, ROOT } from './lib/romdev.mjs';
const dir = ROOT + '/out/gate/height';
mkdirSync(dir, { recursive: true });
const results = [];
for (const gpu of ['webgpu', 'gl']) {
  const h = await openCart('groundswell', { gpu, seed: 42, tag: 'groundswell-height' });
  try {
    const states = [];
    await h.timeline([{ frame: 40, buttons: ['south'], until: 43 }, { frame: 110, buttons: ['south'], until: 113 }], 130);
    for (const [name, frame, button, end, height] of [
      ['start', 140, 'south', 143, 4],
      ['peak', 180, 'south', 529, 24],
      ['depth', 530, 'east', 880, -3],
    ]) {
      await h.timeline([{ frame, buttons: [button], until: end }], name === 'start' ? 179 : end);
      const s = await h.state();
      const values = ['cursor.height', 'game.mana', 'game.shaped_mine', 'game.pop', 'cursor.reach'].map(k => s[k]);
      console.log(gpu, name, values);
      await h.shot(dir + '/' + name + '-' + gpu + '.png');
      assert.equal(values[0], height);
      assert.ok(values[1] > 0 && values[3] > 0 && values[4] > 0);
      states.push(values);
    }
    assert.ok(states[1][2] > 10000 && states[2][2] > states[1][2]);
    results.push(states);
  } finally { await h.close(); }
}
assert.deepEqual(results[0], results[1]);
