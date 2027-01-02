// Geometry check for the baked 3D rider. No GPU or source GLBs required.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';

const kit = readFileSync(new URL('../games/skybreak/assets/ride.bin', import.meta.url));
const parts = [];
const samples = 24,
  poses = 4 * samples,
  helmet = 13;
let at = 0,
  moving = 0;
const aligned = (n) => (n + 3) & ~3;
function read(Type, count) {
  const data = new Type(kit.buffer, kit.byteOffset + at, count);
  at += data.byteLength;
  return data;
}

for (let i = 0; i < 15; i++) {
  const [n, count, frames] = read(Uint32Array, 3);
  assert.ok(n > 0 && n <= 75000 && count && count % 3 === 0 && count <= 300000);
  assert.equal(frames, i < 2 || i === 14 ? poses : 1);
  if (frames > 1) moving += n;
  const indices = read(Uint32Array, count);
  assert.ok(indices.every((v) => v < n));
  const uv = read(Float32Array, 2 * n);
  assert.ok(uv.every(Number.isFinite));
  at += aligned(3 * n);
  const position = [],
    normal = [];
  for (let frame = 0; frame < frames; ++frame) {
    position.push(read(Int16Array, 3 * n));
    normal.push(read(Int8Array, 3 * n));
    at = aligned(at);
  }
  const part = { n, indices, uv, position, normal };
  if (i === helmet) part.motion = Array.from({ length: poses }, () => read(Float32Array, 16));
  parts.push(part);
}
assert.ok(moving <= 23 * 1024, 'Pose atlas overflow');
const mask = read(Uint8Array, parts[0].n);
at += parts[1].n;
assert.ok(read(Uint8Array, parts[0].n).every((v) => v <= 1));
assert.equal(at, kit.length);

// The paired bands and material stitching must be separate from
// the brake hardware, with coverage on both grips at equal reach.
const cockpit = parts[3];
for (const kind of [-1, -2]) {
  const count = [0, 0];
  for (let i = 0; i < cockpit.n; ++i) {
    if (cockpit.uv[2 * i + 1] !== kind) continue;
    ++count[+(cockpit.position[0][3 * i] > 0)];
  }
  assert.ok(Math.min(...count) > 150 && Math.abs(count[0] - count[1]) < 80);
}
const shell = parts[helmet],
  glass = new Set();
for (let i = 0; i < shell.n; ++i) {
  // A zero-packed normal used to leave dead spots on the visor and chin vents.
  const n = shell.normal[0].subarray(3 * i, 3 * i + 3);
  assert.ok(Math.abs(Math.hypot(...n) - 127) < 0.87, 'Bad shell normal at ' + i);
  if (shell.uv[i * 2] > 0.5) glass.add(i);
}
assert.ok(glass.size > 400);
let faces = 0;
for (let i = 0; i < shell.indices.length; i += 3) {
  const [a, b, c] = shell.indices.subarray(i, i + 3);
  if (!glass.has(a) && !glass.has(b) && !glass.has(c)) continue;
  assert.ok(glass.has(a) && glass.has(b) && glass.has(c), 'Lens bleeds into rim');
  ++faces;
}
assert.ok(faces > 780);

// A plausible-looking matrix can still be transposed, delayed by one
// pose, or sampled from the wrong stance. Follow the skinned skull.
const axis = [0, 1, 2];
const head = Array.from(mask.keys()).filter((k) => mask[k] === 255);
assert.ok(head.length > 200);
function center(f) {
  const p = parts[0].position[f];
  return axis.map((i) => head.reduce((sum, k) => sum + p[3 * k + i], 0) / (10000 * head.length));
}
const pivot = center(0);
let worst = 0;
for (const [frame, m] of shell.motion.entries()) {
  assert.ok(m.every(Number.isFinite));
  assert.ok(m[3] === 0 && m[7] === 0 && m[11] === 0 && m[15] === 1);
  for (const i of axis)
    for (const j of axis) {
      const dot = axis.reduce((sum, k) => sum + m[i * 4 + k] * m[j * 4 + k], 0);
      assert.ok(Math.abs(dot - Number(i === j)) < 1e-6);
    }
  const det =
    m[0] * (m[5] * m[10] - m[6] * m[9]) -
    m[4] * (m[1] * m[10] - m[2] * m[9]) +
    m[8] * (m[1] * m[6] - m[2] * m[5]);
  assert.ok(Math.abs(det - 1) < 1e-6);
  const actual = center(frame);
  const residual = axis.map((i) => axis.reduce((s, k) => s + pivot[k] * m[4 * k + i], m[12 + i]) - actual[i]);
  worst = Math.max(worst, Math.hypot(...residual));
}
console.log(
  moving,
  'deforming vertices,',
  faces,
  'lens triangles,',
  poses,
  'poses, max head drift',
  (1000 * worst).toFixed(3),
  'mm',
);
assert.ok(worst < 0.001, 'Helmet is out of sync');

// Project the actual saddle and kit triangles onto a 1 mm grid. The
// inner seams can pass between seat vertices even when both endpoints
// of a crank stroke look clean. Coordinates in the file are 0.1 mm.
const width = 149, saddle = new Float32Array(width * 360), kitSurface = parts[0];
let clearance = Infinity;
function project(p, indices, bike) {
  for (let i = 0; i < indices.length; i += 3) {
    const a = 3 * indices[i], b = 3 * indices[i + 1], c = 3 * indices[i + 2];
    if (Math.max(p[a + 1], p[b + 1], p[c + 1]) < (bike ? 8060 : 7380)) continue;
    const x = p[a] / 10, z = p[a + 2] / 10;
    const x1 = p[b] / 10, z1 = p[b + 2] / 10, x2 = p[c] / 10, z2 = p[c + 2] / 10;
    const lo = Math.max(-74, Math.ceil(Math.min(x, x1, x2)));
    const hi = Math.min(74, Math.floor(Math.max(x, x1, x2)));
    const front = Math.max(-40, Math.ceil(Math.min(z, z1, z2)));
    const back = Math.min(319, Math.floor(Math.max(z, z1, z2)));
    if (lo > hi || front > back) continue;
    const u = x1 - x, v = z1 - z, r = x2 - x, s = z2 - z;
    const det = u * s - v * r;
    if (Math.abs(det) < 1e-6) continue;
    for (let l = front; l <= back; l++) {
      for (let k = lo; k <= hi; k++) {
        const key = (l + 40) * width + k + 74;
        if (!bike && !saddle[key]) continue;
        const j = ((k - x) * s - (l - z) * r) / det;
        const h = ((l - z) * u - (k - x) * v) / det;
        if (j < 0 || h < 0 || j + h > 1) continue;
        const y = (p[a + 1] * (1 - j - h) + j * p[b + 1] + h * p[c + 1]) / 10;
        if (bike) saddle[key] = Math.max(saddle[key], y);
        else if (y > 737) clearance = Math.min(clearance, y - saddle[key]);
      }
    }
  }
}
for (const i of [2, 3]) project(parts[i].position[0], parts[i].indices, true);
assert.ok(saddle.filter((y) => y > 840 && y < 900).length > 14000, 'Missing dropped saddle');
function support(d, radius, edge) {
  const x = Math.max(0, Math.min(1, (radius - Math.abs(d)) / edge));
  return x * x * (3 - 2 * x);
}
for (const part of [kitSurface, parts[1]]) {
  for (const p of part.position) project(p, part.indices, false);
  const middle = new Float32Array(3 * part.n);
  for (const [from, to] of [[0, 1], [1, 2], [1, 3]]) {
    for (const t of [0.25, 0.5, 0.625, 0.75]) {
      for (let f = 0; f < samples; ++f) {
        const a = part.position[from * samples + f], b = part.position[to * samples + f];
        for (let i = 0; i < middle.length; ++i) middle[i] = a[i] + t * (b[i] - a[i]);
        // Follow the same path over the seat as pedalCycle in sbride.mjs.
        if (to === 2) {
          for (let i = 0; i < middle.length; i += 3) {
            const hips = support(middle[i + 1] - 9450, 4350, 2800);
            const legs = support(middle[i + 2] - 2400, 3150, 1650);
            middle[i + 1] += 1600 * t * (1 - t) * hips * legs;
          }
        }
        project(middle, part.indices, false);
      }
    }
  }
}
console.log('Minimum saddle clearance', clearance.toFixed(1), 'mm');
assert.ok(clearance > 4 && Number.isFinite(clearance), 'Riding kit clips the saddle');
