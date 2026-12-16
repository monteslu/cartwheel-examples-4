// rainfield's newcomer gate, on romdev (127.0.0.1:7331), GL and WebGPU: the shipped dual cart's self-playing build
// (rainfield_auto) plays from the title through the pad as a newcomer would, reading only what the screen shows
// (src/bot.c), and must finish level 1: game.level reaches 2 with the spill never full (game.overs 0), having moved,
// turned and dropped pieces through the controls. CONTROL (must fail): the same cart with RAINFIELD_BOT=idle, a
// player who drops every piece where it appears and never moves one, does not finish level 1.
// One frame step a run (never a call a frame: the server is shared), a screenshot at the end of each run.
//   node tests/rainfield-newcomer.mjs [--gpu gl|webgpu|both] [--no-control]
import { mkdirSync } from 'node:fs';
import { join, resolve, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';

const ROOT = resolve(dirname(fileURLToPath(import.meta.url)), '..');
const OUT = join(ROOT, 'out/newcomer');
mkdirSync(OUT, { recursive: true });
const argv = process.argv.slice(2);
const gpuArg = argv.includes('--gpu') ? argv[argv.indexOf('--gpu') + 1] : 'both';
const gpus = gpuArg === 'both' ? ['webgpu', 'gl'] : [gpuArg];
const control = !argv.includes('--no-control');
const BASE = process.env.ROMDEV_URL || 'http://127.0.0.1:7331';
const FRAMES = 90 * 60 + 600; // level 1 is 90 s; the title and the start take a few seconds
const cart = join(ROOT, 'build/cart-wgpu/carts/rainfield_auto.wasc');

async function call(session, tool, args) {
  const r = await fetch(`${BASE}/tool/${tool}`, { method: 'POST', headers: { 'content-type': 'application/json', 'x-romdev-session': session }, body: JSON.stringify(args) });
  const t = await r.text();
  let b; try { b = JSON.parse(t); } catch { b = t; }
  if (!r.ok || (b && (b.isError || b.error))) throw new Error(`${tool}: ${t.slice(0, 800)}`);
  return b;
}
const FIELDS = ['game.level', 'game.overs', 'game.state', 'game.score', 'game.pieces', 'game.boils', 'input.moves', 'input.turns', 'input.drops', 'game.spill', 'game.settles'];
async function run(gpu, idle) {
  const session = `rf-newcomer-${gpu}-${idle ? 'idle' : 'bot'}-${process.pid}`;
  try {
    const l = await call(session, 'loadMedia', { platform: 'wasmcart', path: cart, ...(gpu === 'gl' ? { wgpu: false } : {}) });
    if (gpu === 'webgpu' && l.gpu !== 'webgpu') throw new Error(`asked for WebGPU, got ${l.gpu}`);
    let at = 1;
    if (idle) { await call(session, 'wasm', { op: 'command', text: 'env RAINFIELD_BOT=idle' }); at++; }
    await call(session, 'frame', { op: 'step', frames: FRAMES - at });
    const st = await call(session, 'wasm', { op: 'debugState' });
    const v = {};
    for (const f of st.fields || []) if (FIELDS.includes(f.name)) v[f.name] = f.value ?? f.values;
    const shot = join(OUT, `${gpu}-${idle ? 'idle' : 'bot'}.png`);
    await call(session, 'frame', { op: 'screenshot', path: shot });
    return { gpu: l.gpu, v, shot };
  } finally {
    await call(session, 'host', { op: 'shutdown' }).catch(() => {});
  }
}
let failed = 0;
for (const gpu of gpus) {
  const r = await run(gpu, false);
  const v = r.v;
  const ok = v['game.level'] >= 2 && v['game.overs'] === 0 && v['input.moves'] > 20 && v['input.turns'] > 0 && v['input.drops'] > 10;
  console.log(`${ok ? 'ok  ' : 'FAIL'} newcomer on ${r.gpu}: level ${v['game.level']}, overs ${v['game.overs']}, score ${v['game.score']}, pieces ${v['game.pieces']}, boils ${v['game.boils']}, moves ${v['input.moves']}, turns ${v['input.turns']}, drops ${v['input.drops']}, spill ${(+v['game.spill']).toFixed(2)} (${r.shot})`);
  if (!ok) failed++;
  if (control) {
    const c = await run(gpu, true);
    const passed = c.v['game.level'] >= 2 && c.v['game.overs'] === 0;
    console.log(`${passed ? 'FAIL control passed' : 'ok   control fails as it must'} on ${c.gpu}: level ${c.v['game.level']}, overs ${c.v['game.overs']}, moves ${c.v['input.moves']} (${c.shot})`);
    if (passed) failed++;
  }
}
process.exit(failed ? 1 : 0);
