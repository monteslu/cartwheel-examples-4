// Measure the title and the opening battle separately, including the post passes.
import { openCart } from './lib/romdev.mjs';
import assert from 'node:assert/strict';

function report(gpu, where, r) {
  const samples = (r.series.gpuMs || r.series.gpu).filter(Number.isFinite).sort((a,b) => a-b);
  assert.ok(samples.length);
  const mean = samples.reduce((a,b) => a+b,0) / samples.length;
  const scale = JSON.parse(process.env['CW_GPU_TIMING_SCALE_' + gpu.toUpperCase()] || 'null');
  const ref = typeof scale === 'number' ? mean*scale : scale ? (mean-scale.a)/scale.b : null;
  console.log(gpu, where, 'GPU mean ms', mean.toFixed(2), 'p95', samples[Math.floor(.95*samples.length)].toFixed(2),
    ref ? 'reference ms ' + ref.toFixed(2) : '');
  const passes = r.windows?.at(-1)?.passTimers?.passes || {};
  console.log(Object.entries(passes).filter(([,p]) => p.gpuMs>.03).map(([k,p]) => k+' '+p.gpuMs.toFixed(2)).join(', '));
}
for (const gpu of ['webgpu','gl']) {
  const h = await openCart('trashkingdoms', {gpu, tag:'trash-perf', load: gpu === 'webgpu' ? {gpuTiming:true} : {}});
  const measure = async where => report(gpu, where, await h.timing({
    frames:180, warmup:30, series:true, passTimers:gpu==='webgpu', window:180,
  }));
  try {
    await h.step(60);
    await measure('title');
    const f = h.frame+2;
    await h.timeline([0,10,20].map(t=>({frame:f+t, buttons:['south'], until:f+t+4})), f+32);
    assert.equal((await h.state())['game.phase'],3);
    await measure('battle');
  } finally { await h.close(); }
}
