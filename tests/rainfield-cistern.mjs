// Play from the title, including the saved field selector. No debug setup.
import assert from 'node:assert/strict';
import { mkdirSync } from 'node:fs';
import { openCart, ROOT } from './lib/romdev.mjs';
const dir = ROOT + '/out/gate/cistern';
mkdirSync(dir, { recursive: true });
for (const gpu of ['gl', 'webgpu']) {
  const h = await openCart('rainfield', { gpu, seed: 42, tag: 'rf-cistern' });
  try {
    // Settings, wrap up past Back, choose The Cut, return to Play.
    const keys = ['down', 'south', 'up', 'up', 'right', 'east', 'up', 'south', 'left', 'south'];
    const pad = keys.map((key, i) => ({ buttons: [key], frame: 40 + 30 * i, until: 45 + 30 * i }));
    await h.timeline(pad, 480);
    const s = await h.state();
    assert.equal(s['game.course'], 1);
    assert.ok(s['game.delivered'] > 3 && s['game.delivered'] < 5);
    await h.shot(dir + '/cut-' + gpu + '.png');
    await h.step(960);
    const end = await h.state();
    assert.equal(end['game.overs'], 1);
    assert.equal(end['game.spill'], 0);
    assert.ok(end['game.delivered'] >= 30);
    await h.shot(dir + '/won-' + gpu + '.png');
    console.log('ok', gpu, 'The Cut completed without spilling');
  } finally { await h.close(); }
}
