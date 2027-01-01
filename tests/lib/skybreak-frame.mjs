// A broken 3D pipeline can leave the simulation and the entire 2D HUD
// working. Sample across the full frame, including the sides of dialogs.
import assert from 'node:assert/strict';
import { readPng } from './png.mjs';

export function checkWorld(file) {
  const { w, h, rgb } = readPng(file);
  assert.deepEqual([w, h], [1920, 1080]);
  let seen = 0, textured = 0, count = 0;
  for (let y = 0; y < h; y += 11) for (let x = 0; x < w - 7; x += 13) {
    const at = 3 * (y * w + x);
    const r = rgb[at], g = rgb[at + 1], b = rgb[at + 2];
    if (r + g + b > 72) seen++;
    if (Math.abs(r - rgb[at + 21]) + Math.abs(g - rgb[at + 22]) + Math.abs(b - rgb[at + 23]) > 12)
      textured++;
    count++;
  }
  assert.ok(seen > .38 * count, 'Missing terrain or sky in ' + file);
  assert.ok(textured > .085 * count, 'Missing surface detail in ' + file);
}

// The solo start sits inside the deep shadow below Crownline. A shadow
// target that has never been allocated can cost WebGPU a whole draw.
// Inspect the navy kit separately from the silhouette of individual
// blades, since the sky, dirt and bars remain intact in either failure.
export function checkSprintCover(file, shot) {
  const { w, h, rgb } = readPng(file);
  assert.deepEqual([w, h], [1920, 1080]);
  function sample(x0, y0, x1, y1, hit) {
    let count = 0;
    for (let y = y0; y < y1; ++y) for (let x = x0; x < x1; ++x) {
      const i = 3 * (x + y * w);
      if (hit(rgb[i], rgb[i + 1], rgb[i + 2], rgb[i + 4])) ++count;
    }
    return count / ((x1 - x0) * (y1 - y0));
  }
  if (shot === 'start') {
    const kit = sample(971, 485, 1202, 943, (r, g, b) => b > r + 7 && b > g - 6 && r + g + b < 209);
    assert.ok(kit > .26, 'Missing rider in the shaded start');
  }
  const verge = {
    start: [670, 690, 937, 890],
    air: [894, 622, 995, 740],
    arch: [656, 592, 868, 879],
  };
  const detail = sample(...verge[shot], (r, g, b, next) => Math.abs(g - next) > 21);
  assert.ok(detail > .07, 'Missing grass in ' + shot + ' view');
}

// From the first crest in the Cup, the city and the headland both
// need fine detail. The sky and grass can mask a missing draw in either
// region. Check only the unobstructed Helmet view on the recorded line.
export function checkCrownline(file) {
  const { w, h, rgb } = readPng(file);
  assert.deepEqual([w, h], [1920, 1080]);
  function detail(x0, y0, x1, y1) {
    let count = 0, contrast = 0, haze = 0;
    for (let y = y0; y < y1; y += 2) for (let x = x0; x < x1; x += 2) {
      const i = 3 * (x + y * w);
      const g = rgb[i + 1], b = rgb[i + 2];
      contrast += Math.abs(g - rgb[i + 4]) + Math.abs(g - rgb[i + w * 3 + 1]);
      if (b > rgb[i] * 1.12 && b > g * 1.04) haze++;
      count++;
    }
    return { contrast: contrast / count, haze: haze / count };
  }
  const blocks = detail(67, 412, 644, 721);
  // The rider looks above the landing until the bike clears the crest.
  // Sample the sunlit meadow and cliffs below the river bend.
  const ridge = detail(1170, 371, 1590, 577);
  assert.ok(blocks.contrast > 11, 'Missing riverfront detail in ' + file);
  assert.ok(ridge.contrast > 10 && ridge.haze < .48, 'Obscured headland in ' + file);
}

// At the apex check the three independent renders in the clean view.
// A blank sky, a cloud texture with a broken channel or a missing rig
// can all pass a whole-frame contrast check with this much terrain.
export function checkFlight(file) {
  const { w, h, rgb } = readPng(file);
  assert.deepEqual([w, h], [1920, 1080]);
  let clouds = 0, blue = 0, moon = 0, jersey = 0;
  for (let y = 0; y < 575; ++y) for (let x = 0; x < w; ++x) {
    const i = 3 * (w * y + x);
    const r = rgb[i], g = rgb[i + 1], b = rgb[i + 2];
    if (r > 216 && g > 220 && b > 222) clouds++;
    if (g > 1.3 * r && b > 1.1 * g) blue++;
    if (x >= 547 && x < 622 && y >= 365 && y < 428 && r > 150 && g > 180 && b > 205) moon++;
    if (x >= 966 && x < 1210 && y > 86 && y < 391 && r > 1.6 * g && r > 1.3 * b && r >= 96) jersey++;
  }
  assert.ok(clouds > 30000 && blue > 650000, 'Missing contrast between sky and clouds in ' + file);
  assert.ok(moon > 290 && moon < 790, 'Daylight moon obscured in ' + file);
  assert.ok(jersey > 280, 'Rider missing over crest in ' + file);
}
