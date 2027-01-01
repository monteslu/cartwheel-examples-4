// Run skybreak-crown.mjs gl --soil and webgpu --soil. Follow the
// reflected sky up the lip as the wheel leaves the ground. A dry channel,
// a solid grey stripe and a blown highlight should all fail independently.
import assert from 'node:assert/strict';
import { readPng } from './lib/png.mjs';
import { ROOT } from './lib/romdev.mjs';

// The guide crosses the middle of the old gate-four window. Use
// clear stretches of the two wheel tracks before and after the lip.
const grooves = [
  { ticks: [384, 386], box: [847, 588, 999, 706] },
  { ticks: [445, 447], box: [891, 559, 987, 651] },
];
function channel({ w, h, rgb }, [left, top, right, bottom]) {
  assert.deepEqual([w, h], [1920, 1080]);
  let wet = 0,
    clay = 0,
    white = 0,
    count = 0;
  for (let y = top; y < bottom; y++) {
    for (let x = left; x < right; x++) {
      const index = (y * w + x) * 3;
      const r = rgb[index],
        g = rgb[index + 1],
        b = rgb[index + 2];
      wet += b > 0.78 * g && r > 0.89 * g && r < 1.32 * g && r > 60 && g < 181;
      clay += r > 1.21 * g && g > 1.39 * b && r > 90;
      white += r > 190 && g > 190 && b > 190;
      count++;
    }
  }
  assert.ok(white < count * 0.008, 'Clipped reflection');
  assert.ok(wet > count * 0.022, 'Lost wet channel');
  assert.ok(wet < count * 0.084, 'Uniform grey channel');
  assert.ok(clay > count * 0.09, 'Lost the dry sides of the groove');
  return wet / count;
}
for (const { ticks, box } of grooves)
  for (const tick of ticks) {
    const [gl, web] = ['gl', 'webgpu'].map(gpu =>
      channel(readPng(ROOT + '/out/gate/skybreak/crown-helmet-' + tick + '-' + gpu + '.png'), box),
    );
    console.log(tick, 'reflected fraction GL', gl.toFixed(4), 'WebGPU', web.toFixed(4));
    assert.ok(Math.abs(gl - web) < 0.01, 'Water coverage differs between backends');
  }
const w = 1920,
  h = 1080,
  rgb = new Uint8Array(w * h * 3);
for (const [value, reason] of [
  [0, /Lost wet/],
  [112, /Uniform grey/],
  [255, /Clipped/],
]) {
  rgb.fill(value);
  assert.throws(() => channel({ w, h, rgb }, grooves[0].box), reason);
}
// Even a plausible amount of grey must fail without the dry clay.
for (const { box } of grooves) {
  rgb.fill(0);
  const [x0, y0, x1, y1] = box;
  for (let y = y0; y < y1; ++y) {
    const start = (w * y + x0) * 3;
    rgb.fill(112, start, start + 3 * Math.round(0.05 * (x1 - x0)));
  }
  assert.throws(() => channel({ w, h, rgb }, box), /Lost the dry/);
}
