// Fit the smaller houses along both river banks to the roof ridges in the source map.
// The dimensions in this file are survey pixels. Convert to metres when
// placing a building in the valley. The game needs no CPU texture copy.
import { readPng } from '../tests/lib/png.mjs';
import { writeFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';

const dir = fileURLToPath(new URL('../games/skybreak/assets/', import.meta.url));
const { w, h, rgb } = readPng(dir + 'quays.png');
const scale = 3900 / w;
let seed = 0x8eb6cb0;
function random() {
  seed ^= seed << 13;
  seed ^= seed >>> 17;
  seed ^= seed << 5;
  return (seed >>> 0) / 4294967296;
}
const n = w * h;
const taken = new Uint8Array(n),
  light = new Float32Array(n),
  roof = new Float32Array(n);
const park = new Float32Array(n);
for (let i = 0; i < n; ++i) {
  const r = rgb[3 * i],
    g = rgb[3 * i + 1],
    b = rgb[3 * i + 2];
  light[i] = 0.26 * r + 0.58 * g + 0.16 * b;
  const tile = r > g + 14 && r > b + 34 && r > 111;
  const pale = light[i] > 138 && g < 1.04 * r && b < g + 12;
  const lawn = g > r * 1.008 && b < 0.68 * g && g >= 37;
  roof[i] = tile ? 1 : pale ? 0.84 : light[i] > 103 && r > g && g >= b ? 0.34 : lawn ? -1 : -0.21;
  park[i] = lawn ? 1 : light[i] > 130 || b > g ? -0.82 : -0.09;
}
function cell(x, y) {
  return Math.round(x) + w * Math.round(y);
}
function wanted(x, y) {
  const u = x / w,
    v = y / h;
  if (u > 0.962 || v > 0.949 || u < 0.044 || v < 0.034) return false;
  if (((u - 0.815) / 0.085) ** 2 + ((v - 0.427) / 0.087) ** 2 < 1) return false;
  if (u > 0.57 && v < 0.255 && Math.abs(v + 0.498 * u - 0.535) < 0.044) return false;
  const edge = Math.max(Math.abs(u - .5), Math.abs(v - .5));
  return edge < .402 || random() < (.46 - edge) * 17;
}
// A structure tensor finds the direction along each row of tiles. Where
// two streets meet, give the roof at the centre the stronger vote.
function axis(i) {
  let q = 0,
    t = 0;
  for (let y = -4; y <= 4; ++y)
    for (let x = -4; x <= 4; ++x) {
      const k = i + y * w + x;
      const du = light[k + 1] - light[k - 1],
        dv = light[k + w] - light[k - w];
      const weight = 1 / (2 + x * x + y * y);
      q += weight * (du * du - dv * dv);
      t += weight * (2 * du * dv);
    }
  return 0.5 * Math.atan2(t, q) + Math.PI / 2;
}
const lots = [];
function record(x, y, angle, u, v, r, g, b, tree) {
  const out = Buffer.alloc(12);
  out.writeUInt16LE(Math.round((65535 * (x + 0.5)) / w), 0);
  out.writeUInt16LE(Math.round((65535 * (y + 0.5)) / h), 2);
  out[4] = Math.round((255 * angle) / Math.PI);
  out[5] = Math.round(10 * u * scale);
  out[6] = Math.round(10 * v * scale);
  out[7] = r;
  out[8] = g;
  out[9] = b;
  out[10] = tree ? 1 : 0;
  out[11] = Math.floor(random() * 256);
  lots.push(out);
}
for (let attempt = 0; attempt < 347000; attempt++) {
  const x = Math.floor(random() * w),
    y = Math.floor(random() * h),
    i = cell(x, y);
  if (taken[i] || roof[i] < 0.74 || !wanted(x, y)) continue;
  const a = axis(i),
    c = Math.cos(a),
    s = Math.sin(a);
  const at = (u, v) => cell(x + u * c - v * s, y + u * s + v * c);
  let left = 0,
    right = 0,
    score = 0,
    r = 0,
    g = 0,
    b = 0,
    count = 0;
  for (const dir of [1, -1]) {
    for (let u = dir > 0 ? 0 : 1; u <= 6; u++) {
      const j = at(dir * u, 0),
        k = at(dir * u, 1),
        m = at(dir * u, -1);
      const fit = roof[k] + roof[j] + roof[m];
      if (fit < (u < 2 ? -0.28 : 0.41) || taken[k] || taken[j] || taken[m]) break;
      score += fit;
      for (const v of [j, k, m])
        if (roof[v] > 0.28) {
          r += rgb[3 * v];
          g += rgb[3 * v + 1];
          b += rgb[3 * v + 2];
          ++count;
        }
      if (dir < 0) left = u;
      else right = u;
    }
  }
  if (left + right < 3 || score < (left + right + 1) * 1.12 || !count) continue;
  let width = 1.35;
  for (let v = 2; v <= 3; v++) {
    let side = 0;
    for (let u = -left; u <= right; u++)
      for (const dir of [-1, 1]) {
        const j = at(u, dir * v);
        side += taken[j] ? -10 : roof[j];
      }
    if (side < 0.75 * (left + right + 1)) break;
    width += 0.77;
  }
  const mid = (right - left) / 2;
  record(
    x + mid * c,
    y + mid * s,
    a,
    (right + left + 0.84) / 2,
    width,
    r / count,
    g / count,
    b / count,
    false,
  );
  for (let u = -left - 1; u <= right + 1; u += 0.66)
    for (let v = -width - 0.45; v <= width + 0.45; v += 0.66) taken[at(u, v)] = 1;
}
const buildings = lots.length;
for (let attempt = 0; attempt < 98000; attempt++) {
  const x = Math.floor(random() * w),
    y = Math.floor(random() * h),
    i = cell(x, y);
  if (taken[i] || park[i] < 1 || !wanted(x, y)) continue;
  let cover = 0;
  for (let u = -1; u <= 1; u++) for (let v = -1; v <= 1; v++) cover += park[cell(x + u, y + v)];
  if (cover < 3) continue;
  const radius = 0.58 + random() * 0.92;
  record(
    x,
    y,
    random() * Math.PI,
    radius,
    radius * (0.72 + random() * 0.67),
    rgb[3 * i],
    rgb[3 * i + 1],
    rgb[3 * i + 2],
    true,
  );
  for (let u = -2; u <= 2; u++)
    for (let v = -2; v <= 2; v++) if (u * u + v * v <= 5) taken[cell(x + u, y + v)] = 1;
}
// Local batches let the renderer skip whole neighbourhoods outside the view.
const tile = (b) => (b[1] >> 5) + 8 * (b[3] >> 5);
lots.sort((a, b) => tile(a) - tile(b));
console.log('Houses', buildings, 'trees', lots.length - buildings);
writeFileSync(dir + 'blocks.bin', Buffer.concat(lots));
