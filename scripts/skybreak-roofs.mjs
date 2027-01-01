// Locate actual warm roof patches in the aerial survey, then fit their
// bearing to a small patch of image gradients. Runtime textures are
// GPU-owned, so keep just eight bytes of placement data per address.
import { readPng } from '../tests/lib/png.mjs';
import { writeFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';

const dir = fileURLToPath(new URL('../games/skybreak/assets/', import.meta.url));
function plan(source, path) {
  const outskirts = source === 'county', valley = source === 'valley';
  const { rgb, w, h } = readPng(dir + source + '.png');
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
  const trials = valley ? 184000 : outskirts ? 235000 : 85000;
  for (let trial = 0; trial < trials; ++trial) {
    const x = Math.floor((0.064 + 0.872 * random()) * w);
    const y = Math.floor((0.064 + 0.872 * random()) * h);
    if (occupied[y * w + x]) continue;
    const u = x / w, v = y / h;
    let spacing = 9;
    if (valley) {
      // Fit contiguous clusters in the floodplain. Invert the same
      // registration used to sample valley.png over the county survey.
      const a = u - .50257, b = v - .50643;
      const det = .47347 * .47123 - .00057 * .00026;
      const e = (a * .47123 - b * .00057) / det;
      const n = (b * .47347 - a * .00026) / det;
      const radius = Math.max(Math.abs(e), Math.abs(n));
      if (radius < .408 || Math.hypot(a, b) > .407) continue;
      spacing = 3.38 + 4.3 * (radius - .4);
    } else if (outskirts) {
      // Use the inverse of the two surveys' registration in sbsky.
      // Leave room for the rail yard and the inner survey.
      const a = u - 0.49413, b = v - 0.50314;
      const det = 0.45074 * 0.44792 - 0.00084 * 0.00065;
      const e = (a * 0.44792 - b * 0.00065) / det;
      const n = (b * 0.45074 - a * 0.00084) / det;
      const radius = Math.max(Math.abs(e), Math.abs(n));
      if (radius < .416) continue;
      // On the west bank and beyond the rail cut a roof is still
      // several pixels wide from the trail. Fit whole streets there.
      const fromTown = Math.max(0, radius - .56);
      spacing = Math.min(8, 3.84 + 11.5 * fromTown + (e > .44 || n > .26 ? 1.4 : 0));
      if (u > 0.51 && u < 0.79 && Math.abs(v + 0.45 * u - 0.601) < 0.032) continue;
    } else if ((u - 0.813) ** 2 + (v - 0.431) ** 2 < 0.0067) continue;
    if (!outskirts && v < 0.25 && u > 0.58 && Math.abs(v + 0.52 * u - 0.554) < 0.041) continue;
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
    if (water > (valley ? 2 : 6) || warm < (valley ? 5 : spacing < 6 ? 7 : 9)) continue;
    const gap = Math.ceil(spacing);
    for (let j = -gap; j <= gap; j++) for (let i = -gap; i <= gap; i++) {
      if (i * i + j * j <= spacing * spacing) occupied[(y + j) * w + x + i] = 1;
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
  if (samples.length < 2000 || samples.length > (outskirts ? 32000 : 11000)) throw Error('Check ' + source);
  writeFileSync(dir + path, Buffer.concat(samples));
  console.log(path, samples.length);
}

plan('quays', 'roofs.bin');
plan('county', 'outskirts.bin');
plan('valley', 'villages.bin');
