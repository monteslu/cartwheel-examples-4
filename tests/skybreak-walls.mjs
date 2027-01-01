// Check the descent above the station after --walls --clean on both
// backends. A reversed surface, lost shader or flat shadow can
// preserve the average brightness. Compare features at different scales.
import assert from 'node:assert/strict';
import { readPng } from './lib/png.mjs';
import { ROOT } from './lib/romdev.mjs';
const directory = ROOT + '/out/gate/skybreak/';
function sample({ rgb, w, h }, [x0, y0, width, height]) {
  assert.ok(x0 >= 3 && y0 >= 3 && x0 + width + 4 <= w && y0 + height + 4 <= h);
  const luma = (x, y) => {
    const i = 3 * (y * w + x);
    return 0.213 * rgb[i] + 0.715 * rgb[i + 1] + 0.072 * rgb[i + 2];
  };
  let mean = 0,
    dx = 0,
    dy = 0;
  const lap = new Float32Array(width * height);
  for (let y = 0; y < height; y++)
    for (let x = 0; x < width; x++) {
      const u = x + x0,
        v = y + y0;
      const p = luma(u, v);
      mean += p;
      dx += Math.abs(p - luma(u + 4, v));
      dy += Math.abs(p - luma(u, v + 4));
      lap[y * width + x] = p - 0.25 * (luma(u - 3, v) + luma(u + 3, v) + luma(u, v - 3) + luma(u, v + 3));
    }
  // Reject strong copies of the same texture detail anywhere between
  // 16 pixels and half the span on either axis. Remove the local mean
  // above so large areas of shade don't count as repeated features.
  let peak = 0;
  for (const horizontal of [true, false]) {
    const extent = horizontal ? width : height;
    for (let step = 16; step < extent / 2; step++) {
      const offset = horizontal ? step : step * width;
      let a = 0,
        b = 0,
        c = 0;
      for (let y = 0; y < (horizontal ? height : height - step); y += 3)
        for (let x = 0; x < (horizontal ? width - step : width); x += 3) {
          const i = y * width + x;
          a += lap[i] ** 2;
          b += lap[i + offset] ** 2;
          c += lap[i] * lap[i + offset];
        }
      peak = Math.max(peak, c / Math.sqrt(a * b || 1));
    }
  }
  const n = width * height;
  return [mean / n, dx / n, dy / n, peak];
}
const views = [
  [757, 'spur', [306, 246, 308, 204]],
  [3264, 'grass', [1072, 591, 394, 210]],
  [5052, 'valley', [38, 45, 438, 208]],
  [5052, 'station', [829, 109, 460, 262]],
];
for (const [tick, label, box] of views) {
  const read = gpu => sample(readPng(directory + 'trail-walls-helmet-' + tick + '-' + gpu + '.png'), box);
  const gl = read('gl'),
    wgpu = read('webgpu');
  for (const [backend, m] of [
    ['GL', gl],
    ['WebGPU', wgpu],
  ]) {
    console.log(label, backend, ...m.map(x => x.toFixed(3)));
    assert.ok(m[0] > 25 && m[0] < 215 && m[1] > 2 && m[2] > 2, 'Lost relief in ' + label);
    assert.ok(m[3] < 0.48, 'Strong texture repeat in ' + label);
  }
  for (let i = 0; i < 3; i++) assert.ok(Math.abs(gl[i] - wgpu[i]) < 1.5, 'Lighting changed on ' + label);
}
// A tiled patch can have plenty of contrast. It must fail on
// correlation even if it would pass the brightness and detail tests.
const tile = new Uint8Array(160 * 160 * 3);
for (let y = 0; y < 160; y++)
  for (let x = 0; x < 160; x++) {
    const i = 3 * (y * 160 + x);
    const pattern = ((x % 41) * 177 + y * 119 + (x % 41) * y * 3) % 255;
    tile.fill(pattern, i, i + 3);
  }
const repeated = sample({ w: 160, h: 160, rgb: tile }, [8, 8, 128, 128]);
assert.ok(repeated[3] > 0.999);
