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
