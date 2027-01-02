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
  // 16 pixels and half the span on axes and diagonals. Remove the local mean
  // above so large areas of shade don't count as repeated features.
  let peak = 0;
  const directions = [[1, 0], [0, 1], [1, 1], [-1, 1]];
  for (const [u, v] of directions) {
    const extent = Math.min(u ? width : Infinity, v ? height : Infinity);
    for (let step = 16; step < extent / 2; step++) {
      const offset = step * (u + v * width);
      let a = 0,
        b = 0,
        c = 0;
      for (let y = 0; y < height - v * step; y += 3)
        for (let x = 0; x < width - Math.abs(u) * step; x += 3) {
          const i = y * width + x + (u < 0 ? step : 0);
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
function station({ rgb, w }, cx) {
  // Project across the tilted rim, where an orbiting rail must separate
  // two patches of open sky. A cloud can cross the middle of the ring.
  const channel = (u, v, c = 0) => {
    const x = Math.round(cx + 0.91 * u + 0.41 * v);
    const y = Math.round(159 + 0.91 * v - 0.41 * u);
    return rgb[3 * (y * w + x) + c];
  };
  let near = 0, far = 0, glint = 0, sky = 0;
  for (let u = -96; u <= 96; ++u) {
    const radius = 28.3 * Math.sqrt(1 - (u / 123) ** 2);
    for (const sign of [1, -1]) {
      const v = sign * radius - 1.3;
      let rim = 0;
      for (let i = -2; i <= 2; ++i) rim = Math.max(rim, channel(u, v + i));
      const contrast = rim - Math.max(channel(u, v - 10), channel(u, v + 10));
      if (contrast > 10) {
        if (sign > 0) near++;
        else far++;
      }
      if (contrast > 39) glint++;
    }
    if (channel(u, 0, 2) - channel(u, 0) > 44) sky++;
  }
  return near >= 156 && far >= 95 && glint >= 58 && sky >= 155;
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
    const frame = readPng(directory + 'trail-helmet-up0-' + gpu + '.png');
    assert.ok(station(frame, 1306), 'Lost the ring or the sky through it on ' + gpu);
    // Controls on either side include cloud edges and a patch of clear sky.
    for (const x of [746, 998, 1638, 1767])
      assert.ok(!station(frame, x), 'Mistook sky for the station on ' + gpu);
  }
}
// With --soil, check tests/skybreak-ridgewalk.mjs gl|webgpu --tread --midday.
// A stopped rider looks at the same patch through the 1x, 3x and 7x lenses.
if (process.argv.includes('--soil')) {
  views.length = 0;
  views.push(
    ['fork', 'bank', [1385, 438, 389, 302], 'soil'],
    ['rut', 'shoulder', [1275, 321, 432, 324], 'soil'],
    ['earth', 'tread', [798, 396, 362, 323], 'soil'],
    ['gravel', 'gravel', [882, 586, 409, 351], 'soil'],
    ['edge', 'root mat', [349, 362, 418, 263], 'soil'],
  );
}
for (const [tick, label, box, area = 'walls'] of views) {
  const read = gpu => {
    const file = area === 'soil'
      ? ROOT + '/out/skybreak-ridgewalk/' + tick + '-' + gpu + '.png'
      : directory + 'trail-' + area + '-helmet-' + tick + '-' + gpu + '.png';
    return sample(readPng(file), box);
  };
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
// Copy random pixels along just one diagonal. Neither axis contains a tile.
for (const sign of [-1, 1]) {
  let state = 1985;
  for (let y = 0; y < 160; y++)
    for (let x = 0; x < 160; x++) {
      const i = 3 * (y * 160 + x);
      const prev = x - 31 * sign;
      state = (Math.imul(state, 1664525) + 1013904223) >>> 0;
      const value = y >= 31 && prev >= 0 && prev < 160 ? tile[3 * ((y - 31) * 160 + prev)] : state >>> 24;
      tile.fill(value, i, i + 3);
    }
  const diagonal = sample({ w: 160, h: 160, rgb: tile }, [8, 8, 128, 128]);
  assert.ok(diagonal[3] > 0.999);
}
