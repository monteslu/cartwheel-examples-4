// Pursuit. Enter from either single race, carry the finish margin over
// to the next rolling start, then recover from a deficit or defend a lead.
import assert from 'node:assert/strict';
import { constants, copyFileSync, mkdirSync, mkdtempSync, readFileSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { call, cartPath, openCart, ROOT } from './lib/romdev.mjs';
import { checkWorld } from './lib/skybreak-frame.mjs';

const gpu = process.argv[2] || 'webgpu';
const want = (name) => process.argv.includes('--' + name);
const direct = +want('direct'),
  defend = +want('defend');
const film = want('film'),
  full = want('full');
const tag = 'skybreak-pursuit';
const dir = join(ROOT, 'out', tag);
mkdirSync(dir, { recursive: true });
const stem = (direct ? 'direct-' : '') + (defend ? 'defend-' : 'chase-');
const scratch = full ? mkdtempSync(join(tmpdir(), tag + '-')) : null;
const pad = (name) =>
  readFileSync(join(ROOT, 'tests', 'skybreak-' + name + '.inputs'), 'utf8')
    .trim()
    .split('\n')
    .map((row) => row.split(' ').map(Number))
    .filter((row) => row[0] === direct);
let cart,
  rolling = false;
let pressed = 0,
  bare = Infinity;
const steps = [];
async function play(frames, keys = {}) {
  if (frames <= 0) return;
  if (rolling) {
    steps.push({ frames, input: { ports: [keys] } });
    return;
  }
  await call('input', { op: 'set', ports: [keys] }, cart.session);
  await cart.step(frames);
}
async function tap(key) {
  await play(3, { [key]: true });
  await play(3);
}
async function read() {
  return Object.fromEntries(
    Object.entries(await cart.state())
      .filter(([k]) => k.startsWith('game.'))
      .map(([k, v]) => [k.slice(5), v]),
  );
}
async function mark(key, expect = {}, shot = true) {
  if (rolling) return;
  const s = await read();
  console.log(
    key,
    ...[
      'phase',
      'pursuit',
      'tick',
      'distance',
      'riverGap',
      'pursuitCarry',
      'pursuitBest',
      'trailPumps',
      'fescueRoots',
      'pressedRoots',
      'memoryPages',
    ].map((k) => +s[k]?.toFixed(3)),
  );
  if (shot) {
    const file = join(dir, stem + key + '-' + gpu + '.png');
    await cart.shot(file);
    if (s.phase === 1) checkWorld(file);
  }
  assert.ok(s.memoryPages < 16384 && s.memoryPages > 0);
  if (s.phase === 1) {
    assert.ok(s.fescueRoots > 48000 && s.fescueRoots <= 14 * 10560);
    assert.ok(s.pressedRoots >= 0 && s.pressedRoots < 0.2 * s.fescueRoots);
    pressed = Math.max(pressed, s.pressedRoots);
    bare = Math.min(bare, s.pressedRoots);
  }
  for (const [k, v] of Object.entries(expect)) assert.equal(s[k], v, key + ' ' + k);
  return s;
}
async function grid(cold = false) {
  cart = await openCart('skybreak', { gpu, seed: full ? null : 42, tag });
  await play(15);
  for (let i = 0; i < 3; i++) await tap('down');
  await tap('south');
  if (defend) await tap('down');
  const menu = await mark(
    cold ? 'reopen' : 'single',
    { phase: 0, openRidge: 1 + defend, pursuit: 0 },
    !cold,
  );
  if (menu.direct !== direct) await tap('north');
  if (menu.sunset !== +want('late')) await tap('right');
  for (let i = (3 - menu.camera) % 3; i > 0; --i) await tap('r');
  await tap('l');
  if (full && !cold) {
    await tap('l');
    await mark('off', { phase: 0, openRidge: 1 + defend, pursuit: 0, direct }, false);
    await tap('l');
  }
  return mark(cold ? 'saved' : 'summit', {
    phase: 0,
    direct,
    openRidge: 2,
    pursuit: 1,
    camera: 0,
    showdown: 0,
    pursuitCarry: 0,
    pursuitPosted: 0,
    pursuitUpgrade: 0,
  });
}
async function leg(leg) {
  const top = leg === 1;
  const rows = top
    ? defend
      ? pad('bowl')
      : [[direct, 0, 0, 1]]
    : pad('pursuit').filter(([, won]) => won === defend);
  const changes = new Map();
  const change = (t, keys) => changes.set(t, { ...changes.get(t), ...keys });
  for (const row of rows) {
    const [t, axis, load] = row.slice(-3);
    change(t, { left: axis < 0, right: axis > 0, down: !!load });
  }
  function button(t, key) {
    change(t, { [key]: true });
    change(t + 3, { [key]: false });
  }
  if (film || want('tour')) {
    for (const t of top ? [563, 779, 1101] : [261, 711, 1219]) button(t, 'r');
    for (const t of top ? [51, 1089] : [64, 1288]) button(t, 'l');
  }
  const shots = top
    ? [80, 185, 379, 435, 558, 777, 1105, 1235]
    : [32, 197, 361, 573, 729, 956, 1123, 1292, 1412, 1494, 1568];
  if (!rolling) for (const t of shots) change(t, {});
  change(top ? 1445 : 1740, {});
  const keys = { south: true };
  await play(1, keys);
  let tick = 0;
  for (const t of [...changes.keys()].sort((a, b) => a - b)) {
    await play(t - tick, { ...keys });
    if (!rolling && shots.includes(t))
      await mark(leg + '-' + t, { phase: 1, openRidge: top ? 2 : 1, direct, pursuit: leg, tick: t });
    Object.assign(keys, changes.get(t));
    tick = t;
  }
  await play(3);
}
try {
  if (scratch) {
    copyFileSync(cartPath('skybreak'), join(scratch, 'skybreak.wasc'), constants.COPYFILE_FICLONE);
    process.env.GROUNDSWELL_CART_DIR = scratch;
  }
  const first = await grid();
  rolling = film;
  if (film) await play(113);
  await leg(1);
  const top = await mark('half', {
    phase: defend ? 2 : 3,
    pursuit: 1,
    openRidge: 2,
    pursuitPosted: 1,
    direct,
  });
  const carry = top?.pursuitCarry;
  if (!rolling) {
    assert.equal(carry, Math.round(top.riverGap * 100));
    assert.equal(carry > 0, !!defend);
    assert.ok(Math.abs(carry) < 600);
  }
  await tap('south');
  if (film) await play(108);
  if (full) for (const key of ['north', 'l', 'up', 'down', 'west']) await tap(key);
  const halfway = await mark('stagger', {
    phase: 0,
    tick: 0,
    pursuit: 2,
    pursuitCarry: carry,
    pursuitPosted: 0,
    openRidge: 1,
    direct,
  });
  if (!rolling) assert.ok(Math.abs(100 * halfway.riverGap - carry) < 0.09);
  if (full && !film) {
    await play(1, { south: true });
    await play(201, { south: true, left: true, down: true });
    await play(60);
    const fallen = await mark('fall', {
      phase: 4,
      openRidge: 1,
      pursuit: 2,
      pursuitCarry: carry,
      pursuitPosted: 0,
      pursuitBest: first.pursuitBest,
      direct,
    });
    assert.ok(fallen.fallMetres > 12 && fallen.fallMetres < 77);
  }
  await leg(2);
  if (film) {
    const frames = steps.reduce((total, s) => total + s.frames, 0);
    await call(
      'frame',
      { op: 'video', steps, frames, path: join(dir, stem + gpu + '.mp4') },
      cart.session,
      { timeoutMs: 1200000 },
    );
    rolling = false;
  } else {
    assert.ok(pressed > 20 && pressed > bare * 2);
    console.log('roots under load', bare, pressed);
  }
  const result = await mark('finish', {
    phase: 2,
    openRidge: 1,
    pursuit: 2,
    pursuitPosted: 1,
    direct,
    distance: 1168,
    trailPumps: 5,
    showdown: 0,
  });
  assert.ok(result.riverPasses > 0 && result.riverTime > 26000 && result.riverTime < 28000);
  if (full) assert.equal(result.riverBest, 0);
  assert.equal(result.pursuitBest, Math.max(first.pursuitBest, Math.round(100 * result.riverGap)));
  if (result.riverGap <= 2.25) {
    await tap('r');
    await mark('photo', { phase: 2, finishShot: 3, pursuitBest: result.pursuitBest });
  }
  await tap('south');
  await mark('rematch', {
    phase: 0,
    pursuit: 1,
    pursuitCarry: 0,
    pursuitPosted: 0,
    pursuitBest: result.pursuitBest,
  });
  if (full) {
    assert.equal(result.pursuitUpgrade, 1);
    await cart.close();
    cart = null;
    const saved = await grid(true);
    assert.equal(saved.pursuitBest, result.pursuitBest);
    await tap('north');
    await mark('separate', { phase: 0, pursuitBest: 0, pursuit: 1, direct: 1 - direct }, false);
    await tap('north');
    await tap('east');
    await mark('exit', { phase: 0, pursuit: 0, river: 0 }, false);
  }
} finally {
  if (cart) await cart.close();
  if (scratch) rmSync(scratch, { recursive: true, force: true });
}
