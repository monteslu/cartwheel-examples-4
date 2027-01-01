// Locate actual warm roof patches in the aerial survey, then fit their
// bearing to a small patch of image gradients. Runtime textures are
// GPU-owned, so keep just eight bytes of placement data per address.
import { readPng } from '../tests/lib/png.mjs';
import { writeFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';

const dir = fileURLToPath(new URL('../games/skybreak/assets/', import.meta.url));
const { rgb, w, h } = readPng(dir + 'quays.png');
const light = (x, y) => {
  const i = 3 * (y * w + x);
  return 0.26 * rgb[i] + 0.58 * rgb[i + 1] + 0.16 * rgb[i + 2];
};
const samples = [];
let seed = 0x7bf2cade;
const random = () => {
  seed ^= seed << 13;
  seed ^= seed >>> 17;
  seed ^= seed << 5;
  return (seed >>> 0) / 4294967296;
};
const occupied = new Uint8Array(w * h);
for (let trial = 0; trial < 85000; ++trial) {
  const x = Math.floor((0.064 + 0.872 * random()) * w);
  const y = Math.floor((0.064 + 0.872 * random()) * h);
  if (occupied[y * w + x]) continue;
  const u = x / w, v = y / h;
  if ((u - 0.813) ** 2 + (v - 0.431) ** 2 < 0.0067) continue;
  if (v < 0.25 && u > 0.58 && Math.abs(v + 0.52 * u - 0.554) < 0.041) continue;
  let warm = 0, water = 0, r = 0, g = 0, b = 0, xx = 0, xy = 0, yy = 0;
  for (let dy = -3; dy <= 3; ++dy) for (let dx = -3; dx <= 3; ++dx) {
    const k = 3 * ((y + dy) * w + x + dx);
    const du = light(x + dx + 1, y + dy) - light(x + dx - 1, y + dy);
    const dv = light(x + dx, y + dy + 1) - light(x + dx, y + dy - 1);
    xx += du * du;
    xy += du * dv;
    yy += dv * dv;
    const red = rgb[k], green = rgb[k + 1], blue = rgb[k + 2];
    water += red + 18 < blue && red < 52;
    if (red < 96 || red < green + 9 || red < blue + 18) continue;
    warm++;
    r += red;
    g += green;
    b += blue;
  }
  if (water > 6 || warm < 9) continue;
  for (let j = -9; j <= 9; j++) for (let i = -9; i <= 9; i++) {
    if (i * i + j * j <= 81) occupied[(y + j) * w + x + i] = 1;
  }
  const item = Buffer.alloc(8);
  item.writeUInt16LE(Math.round(65535 * (x + 0.5) / w), 0);
  item.writeUInt16LE(Math.round(65535 * (y + 0.5) / h), 2);
  item[4] = r / warm;
  item[5] = g / warm;
  item[6] = b / warm;
  item[7] = 255 * (0.5 + 0.5 * Math.atan2(2 * xy, xx - yy) / Math.PI);
  samples.push(item);
}
if (samples.length < 2000 || samples.length > 11000) throw Error('Check the quays survey');
writeFileSync(dir + 'roofs.bin', Buffer.concat(samples));
console.log('Skybreak addresses', samples.length);
