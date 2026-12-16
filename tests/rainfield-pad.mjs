// rainfield on the pad alone, on romdev (127.0.0.1:7331), GL and WebGPU: the shipped cart (rainfield.wasc) from its
// title through one input timeline (one call): Play, then two stone pieces walked across the plot with the d-pad,
// turned both ways with the turn buttons and dropped, and the view turned with a shoulder. Holds: the moves, turns and
// drops counted through the actions, two pieces landed (the land is 8 units higher, two four-cell stones), the view a
// quarter round. CONTROL (must fail): the same timeline without the press that starts play, so play starts late (on
// the first drop press, at the title) and the pieces do not land as asked.
//   node tests/rainfield-pad.mjs [--gpu gl|webgpu|both]
import { mkdirSync } from 'node:fs';
import { join, resolve, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';

const ROOT = resolve(dirname(fileURLToPath(import.meta.url)), '..');
const OUT = join(ROOT, 'out/rainfield-pad');
mkdirSync(OUT, { recursive: true });
const argv = process.argv.slice(2);
const gpuArg = argv.includes('--gpu') ? argv[argv.indexOf('--gpu') + 1] : 'both';
const gpus = gpuArg === 'both' ? ['webgpu', 'gl'] : [gpuArg];
const BASE = process.env.ROMDEV_URL || 'http://127.0.0.1:7331';
const cart = join(ROOT, 'build/cart-wgpu/carts/rainfield.wasc');

async function call(session, tool, args) {
  const r = await fetch(`${BASE}/tool/${tool}`, { method: 'POST', headers: { 'content-type': 'application/json', 'x-romdev-session': session }, body: JSON.stringify(args) });
  const t = await r.text();
  let b; try { b = JSON.parse(t); } catch { b = t; }
  if (!r.ok || (b && (b.isError || b.error))) throw new Error(`${tool}: ${t.slice(0, 800)}`);
  return b;
}
function timeline(start) {
  const t = [];
  if (start) t.push({ frame: 40, buttons: ['south'], holdFrames: 4 });
  let f = 140;
  const press = (b, hold = 3, gap = 10) => { t.push({ frame: f, buttons: [b], holdFrames: hold }); f += hold + gap; };
  for (let piece = 0; piece < 2; piece++) {
    for (let i = 0; i < 3; i++) press(piece ? 'left' : 'right');
    press('up'), press('up');
    press('east'), press('west'), press('east');
    press('south', 40, 30); // held: it falls fast and lands
    f += 60;
  }
  press('l');
  return { t, end: f + 60 };
}
async function run(gpu, start) {
  const session = `rf-pad-${gpu}-${start ? 'play' : 'control'}-${process.pid}`;
  try {
    const l = await call(session, 'loadMedia', { platform: 'wasmcart', path: cart, ...(gpu === 'gl' ? { wgpu: false } : {}) });
    const { t, end } = timeline(start);
    await call(session, 'input', { op: 'timeline', timeline: t, untilFrame: end });
    const st = await call(session, 'wasm', { op: 'debugState' });
    const v = {};
    for (const f of st.fields || []) v[f.name] = f.value ?? f.values;
    const shot = join(OUT, `${gpu}-${start ? 'play' : 'control'}.png`);
    await call(session, 'frame', { op: 'screenshot', path: shot });
    const land = (v['game.heights'] || []).reduce((a, h) => a + (h % 100), 0);
    return { gpu: l.gpu, v, land, shot };
  } finally {
    await call(session, 'host', { op: 'shutdown' }).catch(() => {});
  }
}
let failed = 0;
const line = (r) => `moves ${r.v['input.moves']}, turns ${r.v['input.turns']}, drops ${r.v['input.drops']}, pieces ${r.v['game.pieces']}, land ${r.land}, view quarter ${r.v['view.quarter']} (${r.shot})`;
for (const gpu of gpus) {
  const r = await run(gpu, true);
  const ok = r.v['input.moves'] >= 10 && r.v['input.turns'] >= 6 && r.v['input.drops'] >= 2 && r.v['game.pieces'] === 2 && r.land === 8 && r.v['view.quarter'] === -1;
  console.log(`${ok ? 'ok  ' : 'FAIL'} pad on ${r.gpu}: ${line(r)}`);
  if (!ok) failed++;
  const c = await run(gpu, false);
  const passed = c.v['game.pieces'] === 2 && c.land === 8;
  console.log(`${passed ? 'FAIL control passed' : 'ok   control fails as it must'} on ${c.gpu}: ${line(c)}`);
  if (passed) failed++;
}
process.exit(failed ? 1 : 0);
