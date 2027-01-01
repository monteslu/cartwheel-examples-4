// Run skybreak-crown.mjs gl --soil and webgpu --soil. Follow the
// reflected sky up the lip as the wheel leaves the ground. A dry channel,
// a solid grey stripe and a blown highlight should all fail independently.
import assert from 'node:assert/strict';
import { readPng } from './lib/png.mjs';
import { ROOT } from './lib/romdev.mjs';

function channel({ w, h, rgb }) {
  assert.deepEqual([w, h], [1920, 1080]);
  let wet = 0, clay = 0, white = 0, count = 0;
  for (let y = 552; y < 640; y++) {
    for (let x = 820; x < 985; x++) {
      const index = (y * w + x) * 3;
      const r = rgb[index], g = rgb[index + 1], b = rgb[index + 2];
      wet += b > .78 * g && r > .89 * g && r < 1.32 * g && r > 60 && g < 181;
      clay += r > 1.21 * g && g > 1.39 * b && r > 90;
      white += r > 190 && g > 190 && b > 190;
      count++;
    }
  }
  assert.ok(white < count * .008, 'Clipped reflection');
  assert.ok(wet > count * .022, 'Lost wet channel');
  assert.ok(wet < count * .084, 'Uniform grey channel');
  assert.ok(clay > count * .09, 'Lost the dry sides of the groove');
  return wet / count;
}
for (const tick of [611, 619, 625]) {
  const [gl, web] = ['gl', 'webgpu'].map(gpu =>
    channel(readPng(ROOT + '/out/gate/skybreak/crown-helmet-' + tick + '-' + gpu + '.png')));
  console.log(tick, 'reflected fraction GL', gl.toFixed(4), 'WebGPU', web.toFixed(4));
  assert.ok(Math.abs(gl - web) < .01, 'Water coverage differs between backends');
}
const w = 1920, h = 1080, rgb = new Uint8Array(w * h * 3);
for (const [value, reason] of [[0, /Lost wet/], [112, /Uniform grey/], [255, /Clipped/]]) {
  rgb.fill(value);
  assert.throws(() => channel({ w, h, rgb }), reason);
}
