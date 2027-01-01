// Time the actual approach while grass and stone patches stream past.
import { call, openCart } from './lib/romdev.mjs';
import assert from 'node:assert/strict';

const crown = process.argv.includes('--crown');
const cup = process.argv.includes('--cup');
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
    if (cup) {
      for (let tap = 0; tap < 2; tap++) {
        await call('input', { op: 'set', ports: [{ down: true }] }, h.session);
        await h.step(3);
        await call('input', { op: 'set', ports: [{}] }, h.session);
        await h.step(3);
      }
    }
    await call('input', { op: 'set', ports: [{ r: !helmet }] }, h.session);
    await h.step(3);
    await call('input', { op: 'set', ports: [{ south: true }] }, h.session);
    await h.step(16);
    const result = await h.timing({ frames: 130, warmup: 25, series: true });
    const state = await h.state();
    assert.equal(state['game.phase'], 1);
    assert.equal(state['game.route'], crown ? 6 : 0);
    assert.equal(state['game.camera'], helmet ? 0 : 1);
    assert.equal(state['game.cup'], +cup);
    assert.ok(state['game.tick'] >= 125);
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
