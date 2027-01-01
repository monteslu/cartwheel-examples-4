// Time the actual approach while grass and stone patches stream past.
import { call, openCart } from './lib/romdev.mjs';
import assert from 'node:assert/strict';

const trail = process.argv.includes('--trail');
const crown = trail || process.argv.includes('--crown');
const cup = process.argv.includes('--cup');
if (cup && trail) throw new Error('Choose one mode, --cup or --trail.');
const helmet = process.argv.includes('--helmet');
for (const gpu of ['webgpu', 'gl']) {
  const h = await openCart('skybreak', {
    gpu, tag: 'skybreak', load: gpu === 'webgpu' ? { gpuTiming: true } : {},
  });
  try {
    await h.step(15);
    await call('input', { op: 'set', ports: [{ south: true }] }, h.session);
    await h.step(4);
    await call('input', { op: 'set', ports: [{}] }, h.session);
    await h.step(5);
    if (crown) {
      await call('input', { op: 'set', ports: [{ left: true }] }, h.session);
      await h.step(3);
      await call('input', { op: 'set', ports: [{}] }, h.session);
      await h.step(3);
    }
    if (cup || trail) {
      for (let tap = 0; tap < 2; tap++) {
        await call('input', { op: 'set', ports: [{ down: cup, up: trail }] }, h.session);
        await h.step(3);
        await call('input', { op: 'set', ports: [{}] }, h.session);
        await h.step(3);
      }
    }
    await call('input', { op: 'set', ports: [{ r: !helmet }] }, h.session);
    await h.step(3);
    await call('input', { op: 'set', ports: [{ south: true }] }, h.session);
    if (trail) {
      // Time the full city and river reflections, over the lip into
      // the wind and looking through the bend on the landing.
      await h.step(447);
      await call('input', { op: 'set', ports: [{ south: true, west: true }] }, h.session);
      await h.step(3);
      await call('input', { op: 'set', ports: [{ south: true }] }, h.session);
    } else await h.step(16);
    const result = await h.timing({ frames: 130, warmup: 25, series: true });
    const state = await h.state();
    assert.equal(state['game.phase'], 1);
    assert.equal(state['game.route'], crown ? 6 : 0);
    assert.equal(state['game.camera'], helmet ? 0 : 1);
    assert.equal(state['game.cup'], +cup);
    assert.equal(state['game.trail'], +trail);
    assert.ok(state['game.tick'] >= (trail ? 575 : 125));
    if (trail) assert.ok(state['game.lastJump'] > 17);
    for (const [key, values] of Object.entries(result.series)) {
      const samples = values.filter(Number.isFinite).sort((a, b) => a - b);
      if (!samples.length) continue;
      const mean = samples.reduce((a, b) => a + b) / samples.length;
      console.log(gpu, key, 'mean', mean.toFixed(2), 'p95', samples[Math.floor(.95 * samples.length)].toFixed(2));
    }
  } finally {
    await h.close();
  }
}
