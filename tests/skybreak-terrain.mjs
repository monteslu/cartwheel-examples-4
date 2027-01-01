// Run after skybreak-draft.mjs on both backends. The bikes can still pass
// each other with a missing surface program. Check the actual pixels below
// and to the left of the local rider, in shade and again in open sunshine.
import assert from 'node:assert/strict';
import { readPng } from './lib/png.mjs';
import { ROOT } from './lib/romdev.mjs';

// The snowline and sky stay above the verge on this part of Cloudspire.
// A common vertical inversion on both renderers would pass a difference test.
function skyline({ rgb, w, h }) {
  let sky = 0, road = 0, count = 0;
  for (let y = 0; y < .28 * h; y += 4) {
    for (let x = Math.floor(.2 * w); x < .48 * w; x += 4) {
      const top = 3 * (y * w + x);
      const bottom = 3 * ((h - 1 - y) * w + x);
      sky += rgb[top + 2] > 104 && rgb[top + 2] > rgb[top + 1];
      road += rgb[bottom + 2] > 104 && rgb[bottom + 2] > rgb[bottom + 1];
      count++;
    }
  }
  assert.ok(sky - road > .48 * count, 'Skyline missing above the rider');
}

function inspect({ rgb, w, h }) {
  let n = 0, grit = 0, grass = 0, leaves = 0, dirt = 0, ysum = 0;
  for (let y = Math.round(.65 * h); y < .95 * h; y += 2) {
    for (let x = Math.round(.28 * w); x < .60 * w; x += 2) {
      const i = 3 * (y * w + x);
      const r = rgb[i], g = rgb[i + 1], b = rgb[i + 2];
      n++;
      ysum += .21 * r + .72 * g + .07 * b;
      if (r > 1.14 * g && g > 1.12 * b && r > 42) {
        dirt++;
        grit += Math.abs(r - rgb[i + 6]);
      }
      if (g > 1.08 * r && g > 1.33 * b) {
        grass++;
        leaves += Math.abs(g - rgb[i + 7]);
      }
    }
  }
  assert.ok(dirt > n * .045, 'Lost the dirt');
  assert.ok(grass > n * .34, 'Lost the grass');
  assert.ok(grit > dirt * 2, 'Missing gravel detail');
  assert.ok(leaves > grass * 4, 'Flat meadow');
  return { dirt: dirt / n, grass: grass / n, light: ysum / n };
}
const readings = [];
for (const name of ['draft', 'pair', 'draft-landing']) {
  const [gl, web] = ['gl', 'webgpu'].map(gpu => {
    const frame = readPng(ROOT + '/out/gate/skybreak/' + name + '-' + gpu + '.png');
    skyline(frame);
    return inspect(frame);
  });
  for (const key of ['dirt', 'grass', 'light']) {
    const err = Math.abs(gl[key] - web[key]);
    assert.ok(err < (key === 'light' ? 4 : .045), name + ' ' + key + ' differs by ' + err);
  }
  console.log(name, 'GL', gl, 'WebGPU', web);
  readings.push(web.light);
}
assert.ok(readings[2] > 1.25 * readings[1], 'The bank beyond the hollow should be sunlit');
const w = 100, h = 100;
const rgb = new Uint8Array(w * h * 3);
assert.throws(() => inspect({ rgb, w, h }), /Lost the dirt/);
for (let i = 0; i < rgb.length; i += 3) rgb.set([124, 78, 37], i);
assert.throws(() => inspect({ rgb, w, h }), /Lost the grass/);
// A brightly lit blue lower half should fail even with matching backends.
for (let i = rgb.length / 2; i < rgb.length; i += 3) rgb.set([122, 174, 219], i);
assert.throws(() => skyline({ rgb, w, h }), /Skyline missing/);
