// Add local access streets to the primary river survey. Grow out from
// the larger roads, clipping each new street against what's already
// there. Work in metres from the NW corner of the original roof plan.
import { readFileSync, writeFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import assert from 'node:assert/strict';
const game = fileURLToPath(new URL('../games/skybreak/', import.meta.url));
const scale = 3900 / 660;
function survey(file, label) {
  const content = readFileSync(game + 'src/' + file + '.inc', 'utf8');
  const start = content.indexOf(label + ' = {');
  assert(start >= 0);
  const a = content.indexOf('{', start);
  return JSON.parse(
    content
      .slice(a, content.indexOf('};', a) + 1)
      .replaceAll(/\/\/[^\n]*/g, '')
      .replaceAll('TOWN_Y', '0')
      .replaceAll(/([0-9])f\b/g, '$1')
      .replaceAll(/,\s*}/g, '}')
      .replaceAll('{', '[')
      .replaceAll('}', ']'),
  );
}
let seed = 4152701;
function rnd() {
  seed ^= seed << 13;
  seed ^= seed >>> 17;
  seed ^= seed << 5;
  return (seed >>> 0) / 4294967296;
}
const plus = (a, b, t = 1) => [a[0] + b[0] * t, a[1] + b[1] * t];
const sub = (a, b) => plus(a, b, -1);
const dot = ([a, b], [c, d]) => a * c + b * d;
const cross = ([a, b], [c, d]) => a * d - b * c;
const unit = (a, t = 1) => a.map(v => (t * v) / Math.sqrt(dot(a, a)));
const position = ([x, y, z]) => [x + 1220, z + 2170];
function segment(a, b, w) {
  const delta = sub(b, a);
  const len = Math.hypot(...delta);
  return { a, b, dir: unit(delta), len, w };
}
function clearance(p, edge) {
  const d = sub(p, edge.a);
  const nearest = sub(
    d,
    edge.dir.map(x => x * Math.min(edge.len, Math.max(0, dot(d, edge.dir)))),
  );
  return Math.sqrt(dot(nearest, nearest)) - edge.w;
}
const roads = [];
for (const [w, deck, , corners] of survey('avenues', 'avenues[]')) {
  const pts = corners.map(a => a.map(x => x * scale));
  for (let i = 1; i < pts.length; i++) if (i !== deck + 1) roads.push(segment(pts[i - 1], pts[i], w));
}
const plazas = survey('city', 'landmarks[]').map(position);
const river = survey('river', 'channel[]');
const width = survey('avenues', 'width[]');
const rail = survey('rail', 'sleepers[]').map(position);
const blocked = rail.slice(1).map((v, i) => segment(rail[i], v, i < 4 ? 146 : 62));
function onLand(p) {
  const [x, z] = p;
  if (x < -1390 || x > 4150 || z < -1780 || z > 3850) return false;
  const y = (z / scale + 340) / 20;
  const i = Math.floor(y);
  const middle = river[i] + (river[i + 1] - river[i]) * (y - i);
  if (Math.abs(x / scale - middle) < Math.max(width[i], width[i + 1]) + 4.7) return false;
  if (Math.hypot((x - 3180) * 0.82, z - 1665) < 303) return false;
  if (Math.hypot((x - 2618) * 0.92, z - 2833) < 365) return false;
  if (blocked.some(e => clearance(p, e) < 0)) return false;
  return plazas.every(a => dot(sub(p, a), sub(p, a)) > 91 * 91);
}
const primary = roads.length;
// Stop the slow streets before sharp merges. If a lane would end in a
// corner of a public garden leave enough room to turn a vehicle around.
function extend(ancestor, start, depth) {
  const a = plus(ancestor.a, ancestor.dir, start);
  if (!onLand(a)) return;
  const side = rnd() < 0.5 ? 1 : -1;
  const skew = (rnd() - 0.5) * (rnd() < 0.82 ? 0.216 : 0.693);
  const d = unit([
    skew * ancestor.dir[0] - side * ancestor.dir[1],
    skew * ancestor.dir[1] + side * ancestor.dir[0],
  ]);
  let span = 108 + rnd() * (depth ? 245 : 420);
  const w = depth ? 2.29 + 1.46 * rnd() : 2.82 + 1.79 * rnd();
  let meets = false;
  let parent = null;
  for (const road of roads) {
    if (road === ancestor) continue;
    if (clearance(a, road) < 38) return;
    const rel = sub(road.a, a);
    const den = cross(d, road.dir);
    if (Math.abs(den) < 1e-5) continue;
    const s = cross(rel, road.dir) / den;
    if (s < 0 || s > span) continue;
    const t = cross(rel, d) / den;
    if (t < -2 || t > road.len + 2) continue;
    meets = Math.abs(den) > 0.582;
    span = meets ? s : s - 35;
    parent = road;
  }
  if (span < 62) return;
  const interval = 24 + 17 * rnd();
  for (let s = 0; s <= span + 4; s += 8) {
    const p = plus(a, d, Math.min(span, s));
    if (!onLand(p)) {
      span = s - 22;
      meets = false;
      break;
    }
    if (s % 24 || s < 32) continue;
    if (roads.some(r => r !== ancestor && r !== parent && clearance(p, r) < interval)) {
      span = s - 21;
      meets = false;
      break;
    }
  }
  if (span < 63 || (!meets && (span < 89 || rnd() < 0.31))) return;
  const b = plus(a, d, span);
  if (!onLand(b)) return;
  if (roads.some(r => r !== ancestor && r !== parent && clearance(b, r) < interval * 0.8)) return;
  const lane = segment(a, b, w);
  // Distances to the far sides of both junctions. The road mesh stops
  // inside the adjoining asphalt. Give dead ends their turning head.
  lane.near = ancestor.w / Math.abs(cross(d, ancestor.dir));
  lane.far = meets ? parent.w / Math.abs(cross(d, parent.dir)) : 0;
  roads.push(lane);
}
for (let depth = 0; depth < 4; depth++) {
  const sources = roads.slice(0, depth === 1 ? primary : roads.length);
  const queue = [];
  for (const r of sources) {
    const pitch = depth < 2 ? 79 : 62;
    for (let s = 26 + rnd() * 68; s < r.len - 36; s += pitch * (0.71 + 0.85 * rnd()))
      queue.push([r, s, rnd()]);
  }
  queue.sort((a, b) => a[2] - b[2]);
  for (const [r, s] of queue) extend(r, s, depth > 1);
}
const lanes = roads.slice(primary);
const packed = Buffer.alloc(lanes.length * 12);
let metres = 0;
lanes.forEach(({ a, b, w, len, near, far }, i) => {
  [...a, ...b].forEach((v, j) => packed.writeInt16LE(Math.round(v * 7), 12 * i + 2 * j));
  packed.writeUInt16LE(Math.round(w * 100), 12 * i + 8);
  packed[12 * i + 10] = Math.round(near * 10);
  packed[12 * i + 11] = Math.round(far * 10);
  assert(near > 0 && near <= 25 && far <= 25 && len > near + far + 22);
  metres += len;
});
console.log(primary, 'main sections', lanes.length, 'side streets', Math.round(metres / 1000), 'km');
const destination = game + 'assets/courts.bin';
if (process.argv.includes('--check')) {
  assert.ok(packed.equals(readFileSync(destination)), 'Refresh the plan with node scripts/skybreak-courts.mjs');
} else {
  writeFileSync(destination, packed);
}
