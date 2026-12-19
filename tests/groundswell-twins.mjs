// The same picture on GL and on WebGPU: people in every pose, seen from close and from the normal view (where they are drawn
// with fewer facets), and a wood. The share of pixels that differ plainly between the two must be small. CONTROL: 0.6.0's
// cart (GROUNDSWELL_CART_DIR), whose people lost half their bodies on GL from the normal view on, must fail; and, every
// time, one picture set against the next one must.
//   node tests/groundswell-twins.mjs [--keep <dir>]
//   node tests/groundswell-twins.mjs --capture <dir>   save PNGs on a GPU host without ImageMagick
//   node tests/groundswell-twins.mjs --compare <dir>   compare a remote run's six PNGs offline
import { spawnSync } from 'node:child_process';
import { mkdirSync, rmSync } from 'node:fs';
import { join } from 'node:path';
import { openCart, ROOT } from './lib/romdev.mjs';
const opt = (k, d) => (process.argv.includes(k) ? process.argv[process.argv.indexOf(k) + 1] : d);
const modes = ['--compare', '--capture', '--keep'].filter((key) => process.argv.includes(key));
if (modes.length > 1) throw new Error('Choose one of --capture, --compare or --keep');
const [mode] = modes, compare = mode === '--compare';
const dir = mode ? opt(mode, '') : join(ROOT, 'out/twins');
if (!dir || dir.startsWith('--')) throw new Error(`${mode} requires a capture directory`);
if (!compare) mkdirSync(dir, { recursive: true });
const LOOKS = [['close', 0, 0.5], ['normal', 1, 0.2], ['woods', 2, 1]];
if (!compare) for (const gpu of ['gl', 'webgpu']) {
  const h = await openCart('groundswell', { gpu, seed: 1, tag: 'gs-twins' });
  try {
    await h.step(200);
    await h.timeline([{ frame: h.frame + 2, buttons: ['south'], until: h.frame + 8 }, { frame: h.frame + 40, buttons: ['west'], until: h.frame + 44 }, { frame: h.frame + 100, buttons: ['south'], until: h.frame + 104 }], h.frame + 140);
    for (const c of ['part grass 0', 'mini 0', 'goto 80 140', 'poses 2']) await h.command(c);
    for (const [name, step, zoom] of LOOKS) {
      if (name === 'woods') await h.command('poses 0'), await h.command('woods 1');
      await h.command(`step ${step}`), await h.command(`zoom ${zoom}`);
      await h.step(160);
      await h.shot(join(dir, `${name}-${gpu}.png`));
    }
  } finally { await h.close(); }
}
if (mode === '--capture') {
  console.log(`Captured six frames. Run node tests/groundswell-twins.mjs --compare ${dir} with ImageMagick to check them.`);
  process.exit(0);
}
const px = (f) => {
  const result = spawnSync('convert', [f, '-resize', '1920x1080!', '-crop', '1500x680+210+190', '+repage', '-blur', '0x1.5', '-depth', '8', 'rgb:-'], { maxBuffer: 1 << 24 });
  if (result.error) throw result.error;
  if (result.status || result.stdout.length !== 1500 * 680 * 3)
    throw new Error(`Could not read ${f} with ImageMagick: ${result.stderr}`);
  return result.stdout;
};
const apart = (a, b) => { const p = px(join(dir, a)), q = px(join(dir, b)); let n = 0; for (let i = 0; i < p.length; i += 3) if (Math.abs(p[i] - q[i]) + Math.abs(p[i + 1] - q[i + 1]) + Math.abs(p[i + 2] - q[i + 2]) > 90) n++; return 300 * n / p.length; };
let failed = 0;
for (const [name] of LOOKS) {
  const d = apart(`${name}-gl.png`, `${name}-webgpu.png`);
  console.log(`${d < 1.0 ? 'ok  ' : 'FAIL'} ${name}: ${d.toFixed(2)}% of the picture differs between GL and WebGPU`);
  if (d >= 1.0) failed++;
}
const c = apart('close-gl.png', 'normal-webgpu.png');
console.log(`${c > 3 ? 'ok  ' : 'FAIL'} control: two different pictures differ in ${c.toFixed(2)}%`);
if (c <= 3) failed++;
if (!mode) rmSync(dir, { recursive: true, force: true });
process.exit(failed ? 1 : 0);
