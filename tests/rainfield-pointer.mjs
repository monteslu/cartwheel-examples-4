// rainfield's pointer gate, on romdev (127.0.0.1:7331), GL and WebGPU: the shipped cart played by pointer alone, each
// step through another of wasmcart's pointer slots (0 is the mouse, 1 to 9 are fingers), so a game that read only the
// mouse would fail it:
//   tap     slot 0 (the mouse) taps a cell: the piece goes there and drops (the stone lands on that cell)
//   drag    slot 3 presses on the island and drags to another cell over a dozen frames: the piece follows, nothing drops
//   turn    slot 5 taps the turn button the game draws: the piece turns a quarter
//   drop    slot 7 taps the drop button: the piece lands where it stands
//   calm    slot 9 taps the calm button: a calm is spent
// and the touch buttons show once a pointer is used (input.touch_ui). Each step is one input call and one frame range.
// CONTROL (must fail): the same cart with RAINFIELD_TOUCH=off, a game that reads no pointer, fails every step.
//   node tests/rainfield-pointer.mjs [--gpu gl|webgpu|both] [--no-control]
import { mkdirSync } from 'node:fs';
import { join, resolve, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';

const ROOT = resolve(dirname(fileURLToPath(import.meta.url)), '..');
const OUT = join(ROOT, 'out/pointer');
mkdirSync(OUT, { recursive: true });
const argv = process.argv.slice(2);
const gpuArg = argv.includes('--gpu') ? argv[argv.indexOf('--gpu') + 1] : 'both';
const gpus = gpuArg === 'both' ? ['webgpu', 'gl'] : [gpuArg];
const control = !argv.includes('--no-control');
const BASE = process.env.ROMDEV_URL || 'http://127.0.0.1:7331';
const cart = join(ROOT, 'build/cart-wgpu/carts/rainfield.wasc');

async function call(session, tool, args) {
  const r = await fetch(`${BASE}/tool/${tool}`, { method: 'POST', headers: { 'content-type': 'application/json', 'x-romdev-session': session }, body: JSON.stringify(args) });
  const t = await r.text();
  let b; try { b = JSON.parse(t); } catch { b = t; }
  if (!r.ok || (b && (b.isError || b.error))) throw new Error(`${tool}: ${t.slice(0, 800)}`);
  return b;
}

async function run(gpu, off) {
  const session = `rf-pointer-${gpu}-${off ? 'off' : 'on'}-${process.pid}`;
  const c = (tool, args) => call(session, tool, args);
  const fields = async () => {
    const st = await c('wasm', { op: 'debugState' });
    const v = {};
    for (const f of st.fields || []) v[f.name] = f.value ?? f.values;
    return v;
  };
  const cmd = async (text) => { const r = await c('wasm', { op: 'command', text }); return r.reply ?? r; };
  const where = async (text) => { const r = await cmd(`where ${text}`); return typeof r === 'string' ? JSON.parse(r) : r; };
  const ptr = (id, x, y, left, active = true) => c('input', { op: 'pointer', id, x: Math.round(x), y: Math.round(y), left, active });
  const step = (n) => c('frame', { op: 'step', frames: n });
  // a press and a release a few frames apart, then the rest of the range (a slot above 0 lifts the finger)
  const tap = async (id, p, after) => { await ptr(id, p.x, p.y, true); await step(3); await ptr(id, p.x, p.y, false, id === 0); await step(after); };
  const res = [];
  try {
    const l = await c('loadMedia', { platform: 'wasmcart', path: cart, ...(gpu === 'gl' ? { wgpu: false } : {}) });
    if (gpu === 'webgpu' && l.gpu !== 'webgpu') throw new Error(`asked for WebGPU, got ${l.gpu}`);
    if (off) await cmd('env RAINFIELD_TOUCH=off');
    await step(240);
    await cmd('stage tremor'); // play starts on a walled board whose middle is a block of stone
    await step(60);
    let v = await fields();
    // tap (slot 0): a cell on the far side of the board
    const T = [9, 9];
    const tw = await where(`${T[0]} ${T[1]}`);
    const h0 = v['game.heights'][T[1] * 12 + T[0]], p0 = v['game.pieces'];
    await tap(0, tw, 90);
    v = await fields();
    const h1 = v['game.heights'][T[1] * 12 + T[0]];
    res.push(['tap (slot 0, the mouse)', v['game.pieces'] === p0 + 1 && h1 === h0 + 1 && v['input.taps'] === 1,
      `pieces ${p0} -> ${v['game.pieces']}, cell ${T} ${h0} -> ${h1}, taps ${v['input.taps']}, where hit ${tw.hit_x},${tw.hit_z}`]);
    res.push(['touch buttons show', v['input.touch_ui'] === 1, `input.touch_ui ${v['input.touch_ui']}`]);
    // drag (slot 3): from the middle to a corner over twelve frames; the piece follows and does not drop
    const A = await where('6 6'), B = await where('2 9');
    const p1 = v['game.pieces'];
    await ptr(3, A.x, A.y, true); await step(2);
    for (let i = 1; i <= 6; i++) { await ptr(3, A.x + (B.x - A.x) * i / 6, A.y + (B.y - A.y) * i / 6, true); await step(2); }
    await ptr(3, B.x, B.y, false, false); await step(4);
    v = await fields();
    res.push(['drag (slot 3)', v['piece.x'] === 2 && v['piece.z'] === 9 && v['game.pieces'] === p1 && v['input.drags'] === 1,
      `piece at ${v['piece.x']},${v['piece.z']} (want 2,9), pieces ${p1} -> ${v['game.pieces']}, drags ${v['input.drags']}`]);
    // turn (slot 5)
    const r0 = v['piece.rot'];
    await tap(5, await where('button 0'), 4);
    v = await fields();
    res.push(['turn button (slot 5)', v['piece.rot'] === ((r0 + 1) & 3), `rot ${r0} -> ${v['piece.rot']}`]);
    // drop (slot 7)
    const p2 = v['game.pieces'];
    await tap(7, await where('button 1'), 90);
    v = await fields();
    res.push(['drop button (slot 7)', v['game.pieces'] === p2 + 1, `pieces ${p2} -> ${v['game.pieces']}`]);
    // calm (slot 9)
    const c0 = v['game.calms'];
    await tap(9, await where('button 2'), 4);
    v = await fields();
    res.push(['calm button (slot 9)', c0 > 0 && v['game.calms'] === c0 - 1, `calms ${c0} -> ${v['game.calms']}`]);
    const shot = join(OUT, `${gpu}-${off ? 'off' : 'on'}.png`);
    await c('frame', { op: 'screenshot', path: shot });
    return { gpu: l.gpu, res, shot };
  } finally {
    await c('host', { op: 'shutdown' }).catch(() => {});
  }
}

let failed = 0;
for (const gpu of gpus) {
  const r = await run(gpu, false);
  for (const [name, ok, detail] of r.res) {
    console.log(`${ok ? 'ok  ' : 'FAIL'} ${name} on ${r.gpu}: ${detail}`);
    if (!ok) failed++;
  }
  console.log(`     (${r.shot})`);
  if (control) {
    const c = await run(gpu, true);
    const passed = c.res.filter(([, ok]) => ok).map(([n]) => n);
    if (passed.length) { console.log(`FAIL control passed on ${c.gpu}: ${passed.join(', ')}`); failed++; }
    else console.log(`ok   control (RAINFIELD_TOUCH=off) fails every step as it must on ${c.gpu}`);
  }
}
process.exit(failed ? 1 : 0);
