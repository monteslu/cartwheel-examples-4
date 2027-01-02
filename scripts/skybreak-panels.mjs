// Some WebGPU devices negotiate a 4096-pixel limit even on a desktop GPU.
// Fold the panorama at build time. The RGBA channels encode independent
// measurements (including the moon), so no resizing or alpha blending here.
import { basename } from 'node:path';
import { readRgba, writeRgba } from '../tests/lib/png.mjs';

const [, , source, target, check] = process.argv;
if (!target || source === target) throw new Error('Expected a source PNG and a separate output path');
const divide = basename(source) === 'divide.png';
const { w, h, rgba } = readRgba(source);
if (w !== (divide ? 7680 : 8192) || h !== (divide ? 1540 : 1280))
  throw new Error(`${source}: unexpected panorama ${w}x${h}`);

// Keep the same mipmap phase either side of a cut. At least 64 px of
// azimuth past both edges feed anisotropic filtering across it. See
// sbpanels.mjs and divide.inc for the inverse coordinate transforms.
const stride = divide ? 3840 : 2752, rise = divide ? 1664 : 1344;
const left = 64, top = divide ? 64 : 32;
const width = stride + 2 * left, height = Math.ceil(w / stride) * rise;
const image = Buffer.alloc(width * height * 4);
for (let y = 0; y < height; ++y) {
  const row = Math.min(h - 1, Math.max(0, y % rise - top));
  const start = (Math.floor(y / rise) * stride - left + w) % w;
  const len = Math.min(w - start, width);
  rgba.copy(image, y * width * 4, (row * w + start) * 4, (row * w + start + len) * 4);
  if (len < width)
    rgba.copy(image, (y * width + len) * 4, row * w * 4, (row * w + width - len) * 4);
}
writeRgba(target, width, height, image);
if (check === '--check') {
  const atlas = readRgba(target);
  if (atlas.w !== width || atlas.h !== height || Math.max(width, height) > 4096)
    throw new Error('Bad atlas dimensions');
  for (let j = 0; j < height; ++j) {
    const panel = Math.floor(j / rise);
    const y = Math.max(0, Math.min(h - 1, j - panel * rise - top));
    for (let i = 0; i < width; ++i) {
      const x = (panel * stride + i - left + w) % w;
      if (atlas.rgba.readUInt32LE(4 * (j * width + i)) !== rgba.readUInt32LE(4 * (y * w + x)))
        throw new Error(`${target}: different RGBA at (${i},${j})`);
    }
  }
  console.log(`${basename(source)}: ${width} x ${height}, checked ${width * height} RGBA texels including gutters`);
}
