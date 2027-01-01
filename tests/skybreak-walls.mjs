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
if (process.argv.includes('--grove')) {
  // After --grove --clean and --look --clean, check small details at
  // tyre distance as well as the open slopes seen from the next crest.
  views.push(
    [2731, 'wheel track', [763, 594, 231, 110], 'grove'],
    [2731, 'seed heads', [1300, 283, 368, 231], 'grove'],
    [2754, 'far grass', [1250, 517, 343, 158], 'grove'],
    [3241, 'outer edge', [510, 426, 265, 239], 'grove'],
  );
  for (const gpu of ['gl', 'webgpu']) {
    const { rgb, w } = readPng(directory + 'trail-helmet-up0-' + gpu + '.png');
    // Measure contrast across the tilted station. The open centre
    // stays blue. A thin sunlit edge should survive the wide lens.
    let rail = 0,
      glint = 0,
      centre = 0,
      n = 0;
    for (let y = -59; y <= 61; y++)
      for (let x = -114; x <= 117; x++) {
        const u = 0.91 * x - 0.41 * y,
          v = 0.91 * y + 0.41 * x;
        if (Math.abs(u) > 126 || Math.abs(v) > 33) continue;
        const red = rgb[3 * ((159 + y) * w + 1306 + x)];
        rail += red > 92;
        glint += red > 149;
        if (Math.abs(u) < 44 && Math.abs(v) < 8) {
          n++;
          centre += red;
        }
      }
    assert.ok(
      rail > 830 && rail < 3700 && glint > 82 && centre / n < 86,
      'Lost the ring or the sky through it on ' + gpu,
    );
  }
}
for (const [tick, label, box, area = 'walls'] of views) {
  const read = gpu =>
    sample(readPng(directory + 'trail-' + area + '-helmet-' + tick + '-' + gpu + '.png'), box);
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
