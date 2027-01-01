// Run after skybreak-play.mjs --lower on GL and WebGPU. A gap between
// the ends of the two rock grids exposes sharp valley trees through
// the mist in the lower left corner of the shoulder camera.
import assert from 'node:assert/strict';
import { readPng } from './lib/png.mjs';
import { ROOT } from './lib/romdev.mjs';

function inspect({ w, h, rgb }) {
  assert.equal(w, 1920);
  assert.equal(h, 1080);
  let dark = 0, edges = 0, green = 0;
  for (let y = 941; y < 1017; ++y) {
    for (let x = 452; x < 600; ++x) {
      const k = 3 * (w * y + x) + 1;
      green += rgb[k];
      dark += rgb[k] < 85;
      edges += Math.abs(rgb[k + 3] - rgb[k]) > 11;
    }
  }
  const mean = green / (76 * 148);
  assert.ok(mean > 90 && mean < 182, 'Missing ravine haze');
  assert.ok(dark < 420 && edges < 210, 'Visible hole below the opposing spur');
  return { dark, edges, mean };
}

const frames = ['gl', 'webgpu'].map(gpu => readPng(ROOT + '/out/gate/skybreak/lower-1320-' + gpu + '.png'));
const [gl, webgpu] = frames.map(inspect);
assert.ok(Math.abs(gl.mean - webgpu.mean) < 3);
console.log('Ravine at 467 m', gl, webgpu);
const control = frames[0];
for (let y = 947; y < 994; ++y) {
  const i = 3 * (y * control.w + 474);
  control.rgb.fill(38, i, i + 3 * (y - 947));
}
assert.throws(() => inspect(control), /Visible hole/);
