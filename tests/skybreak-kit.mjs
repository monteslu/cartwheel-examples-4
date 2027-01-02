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
