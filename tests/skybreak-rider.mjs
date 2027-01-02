// Use the 1080p Shoulder frames from skybreak-play.mjs --views on each
// backend. Physics and debug state alone cannot catch missing rider shaders.
import assert from 'node:assert/strict';
import { readPng } from './lib/png.mjs';
import { ROOT } from './lib/romdev.mjs';

function landmark(frame, x, y, width, height) {
  let light = 0, dark = 0, white = 0, fabric = 0, sq = 0;
  for (let j = y; j < y + height; ++j) {
    for (let i = x; i < x + width; ++i) {
      const k = 3 * (j * frame.w + i);
      const r = frame.rgb[k], g = frame.rgb[k + 1], b = frame.rgb[k + 2];
      const l = .21 * r + .72 * g + .07 * b;
      light += l;
      sq += l * l;
      dark += l < 52;
      white += l > 170;
      fabric += b > r * 1.17 && l > 10 && l < 82;
    }
  }
  const n = width * height;
  return { light: light / n, dark: dark / n, white: white / n, fabric: fabric / n,
    contrast: Math.sqrt(Math.max(0, sq / n - (light / n) ** 2)) };
}

function inspect(frame) {
  assert.equal(frame.w, 1920);
  assert.equal(frame.h, 1080);
  const helmet = landmark(frame, 1014, 532, 100, 55);
  const jersey = landmark(frame, 1050, 590, 69, 52);
  const shorts = landmark(frame, 1057, 757, 51, 47);
  const chain = landmark(frame, 1100, 914, 87, 65);
  assert.ok(helmet.contrast > 29 && helmet.dark > .33, 'Lost the shell');
  assert.ok(jersey.white > .13 && jersey.dark > .3, 'Missing number on the jersey');
  assert.ok(shorts.fabric > .62 && shorts.light > 19, 'Lost the fabric on the thigh');
  assert.ok(chain.dark > .27 && chain.contrast > 24, 'Lost the rear hub');
  return { helmet, jersey, shorts, chain };
}

const [gl, web] = ['gl', 'webgpu'].map(backend => {
  const frame = readPng(ROOT + '/out/gate/skybreak/shoulder-' + backend + '.png');
  const results = inspect(frame);
  // Remove just the new fabric channel. The rest of the bike is intact.
  const bare = { ...frame, rgb: new Uint8Array(frame.rgb) };
  for (let row = 757; row < 804; row++) {
    const offset = 3 * (row * frame.w + 1057);
    bare.rgb.fill(6, offset, offset + 51 * 3);
  }
  assert.throws(() => inspect(bare), /fabric/);
  return results;
});
for (const key of Object.keys(gl)) {
  for (const field of Object.keys(gl[key])) {
    const tolerance = field === 'contrast' || field === 'light' ? 4 : .04;
    assert.ok(Math.abs(gl[key][field] - web[key][field]) < tolerance, key + ' ' + field);
  }
  console.log(key, 'GL', gl[key].light.toFixed(2), 'WebGPU', web[key].light.toFixed(2));
}

// The close-up on First dive exposes the chest and both brake levers.
// The back number alone still passes with the stock hand pose or with
// the front UVs stretched down the length of the shirt.
if (process.argv.includes('--finish')) {
  for (const gpu of ['gl', 'webgpu']) {
    const shot = step => readPng(ROOT + '/out/gate/skybreak/sprint-' + step + '-' + gpu + '.png');
    const front = shot('look-24-2');
    const chest = landmark(front, 570, 420, 117, 67);
    // The peak shades the number in the late light. Read strokes in
    // both digits against the gaps in the ink, even in full shadow.
    const strokes = [[604,435], [626,448], [606,455], [613,470], [656,434], [668,449], [654,469]];
    const gaps = [[646,446], [619,461], [619,420], [632,481], [681,452]];
    function printed(frame) {
      const light = ([x, y]) => landmark(frame, x, y, 7, 5).light;
      return Math.min(...strokes.map(light)) - Math.max(...gaps.map(light)) > 61;
    }
    assert.ok(chest.contrast > 38 && printed(front), 'Missing front number');
    const broken = { ...front, rgb: new Uint8Array(front.rgb) };
    for (let y = 449; y < 454; ++y) {
      const at = (y*front.w+668)*3;
      broken.rgb.fill(26, at, at+7*3);
    }
    assert.equal(printed(broken), false);
    const lens = landmark(front, 536, 268, 91, 19);
    assert.ok(lens.light > 77 && lens.contrast > 11, 'Missing lens reflections');
    for (const [x, y] of [[320, 535], [680, 580]]) {
      // The orange tabs on the index fingers wrap over the levers.
      let count = 0;
      for (let j = y; j < y + 60; ++j) for (let i = x; i < x + 82; ++i) {
        const at = (j * front.w + i) * 3;
        const r = front.rgb[at];
        count += r > 172 && r > 1.6 * front.rgb[at + 1] && front.rgb[at + 2] < 90;
      }
      assert.ok(count > 33, 'Missing glove at ' + x);
    }
    // Shaded grass alone can cover more than half of the crop. Check
    // the orange slashes in the actual results wordmark as well.
    function wordmark(f) {
      let count = 0;
      for (let y = 69; y < 137; ++y) for (let x = 1190; x < 1260; ++x) {
        const p = (y*f.w+x)*3;
        count += f.rgb[p] > 200 && f.rgb[p] > 1.15*f.rgb[p+1] && f.rgb[p+2] < 101;
      }
      return count;
    }
    const panel = f => landmark(f, 1190, 45, 620, 904).dark;
    const plain = shot('plain-24');
    assert.ok(panel(front) > .79 && wordmark(front) > 975, 'Missing results');
    assert.ok(panel(front) - panel(plain) > .31 && wordmark(plain) < 45, 'Results still visible');
    console.log('Finish controls, goggles and kit', gpu, 'ok');
  }
}
