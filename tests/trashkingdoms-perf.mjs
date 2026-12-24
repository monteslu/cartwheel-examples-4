// Measure the title, overview and tracking camera separately, including the post passes.
import { openCart } from './lib/romdev.mjs';
import assert from 'node:assert/strict';

function report(gpu, where, r) {
  const samples = (r.series.gpuMs || r.series.gpu).filter(Number.isFinite).sort((a, b) => a - b);
  assert.ok(samples.length);
  const mean = samples.reduce((a, b) => a + b, 0) / samples.length;
  const scale = JSON.parse(process.env['CW_GPU_TIMING_SCALE_' + gpu.toUpperCase()] || 'null');
  const ref = typeof scale === 'number' ? mean * scale : scale ? (mean - scale.a) / scale.b : null;
  console.log(
    gpu,
    where,
    'GPU mean ms',
    mean.toFixed(2),
    'p95',
    samples[Math.floor(0.95 * samples.length)].toFixed(2),
    ref ? 'reference ms ' + ref.toFixed(2) : '',
  );
  const passes = r.windows?.at(-1)?.passTimers?.passes || {};
  console.log(
    Object.entries(passes)
      .filter(([, p]) => p.gpuMs > 0.03)
      .map(([k, p]) => k + ' ' + p.gpuMs.toFixed(2))
      .join(', '),
  );
}
for (const gpu of ['webgpu', 'gl']) {
  const h = await openCart('trashkingdoms', {
    gpu,
    tag: 'trash-perf',
    load: gpu === 'webgpu' ? { gpuTiming: true } : {},
  });
  const measure = async (where) =>
    report(
      gpu,
      where,
      await h.timing({
        frames: 180,
        warmup: 30,
        series: true,
        passTimers: gpu === 'webgpu',
        window: 180,
      }),
    );
  try {
    await h.step(60);
    await measure('title');
    const f = h.frame + 2;
    await h.timeline(
      [
        { frame: f, buttons: ['south'], until: f + 3 },
        { frame: f + 5, buttons: ['south'], until: f + 7 },
        { frame: f + 8, buttons: ['right'], until: f + 180 },
        { frame: f + 185, buttons: ['south'], until: f + 189 },
      ],
      f + 195,
    );
    assert.equal((await h.state())['game.phase'], 1);
    await measure('overview');
    assert.equal((await h.state())['board.skipped'], 0);
    const zoom = h.frame + 2;
    await h.timeline([{ frame: zoom, buttons: ['r'], until: zoom + 60 }], zoom + 80);
    assert.equal((await h.state())['map.zoom'], 365);
    await measure('tracking');
    assert.equal((await h.state())['board.skipped'], 0);
    assert.equal((await h.state())['game.phase'], 1);
  } finally {
    await h.close();
  }
}
