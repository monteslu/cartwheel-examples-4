// Run on a timing lane. Report actual measurements, independent of lane scaling.
import { openCart, call } from './lib/romdev.mjs';
import assert from 'node:assert/strict';
for (const gpu of ['gl', 'webgpu']) {
  const h = await openCart('rainfield', { gpu, tag: 'rf-perf', load: gpu === 'webgpu' ? { gpuTiming: true } : {} });
  try {
    await h.step(120);
    for (const scene of ['lake', 'fill', 'leak']) {
      await h.command('stage ' + scene);
      const result = await call('frame', { op: 'timing', frames: 240, warmup: 30, series: true }, h.session);
      const times = result.series.gpuMs.filter(Number.isFinite).sort((a, b) => a - b);
      assert.ok(times.length >= 200, 'missing GPU timings');
      const mean = times.reduce((a, b) => a + b) / times.length;
      console.log(gpu, scene, 'GPU mean', mean.toFixed(2), 'ms, p95', times[Math.floor(times.length * 0.95)].toFixed(2), 'ms');
      assert.equal((await h.state())['cw.three.missing'] ?? 0, 0);
    }
  } finally { await h.close(); }
}
