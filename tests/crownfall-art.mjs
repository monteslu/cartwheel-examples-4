import { mkdirSync } from 'node:fs';
import { openCart, ROOT } from './lib/romdev.mjs';
import assert from 'node:assert/strict';
const dir = ROOT + '/out/gate/crownfall';
mkdirSync(dir, { recursive: true });
const h = await openCart('crownfall', { gpu: 'webgpu', seed: 42, tag: 'crown-art' });
try {
  await h.step(90);
  for (const [mode, name] of ['title','cover','icon','background','logo'].entries()) {
    assert.equal((await h.command('gallery ' + mode)).art, mode);
    await h.step(4);
    await h.shot(dir + '/' + name + '-webgpu.png');
    const s = await h.state();
    console.log(name,s['arena.champion_vertices'],(await h.command('pipeline')).missing_states);
    assert.equal(s['arena.champion_overflow'], 0);
    assert.ok(s['arena.champion_vertices'] > 0);
  }
  assert.equal((await h.command('pipeline')).missing_states, '');
} finally { await h.close(); }
