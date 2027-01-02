// A loaded bank, a jump across the dirt line and a turn back from the cliff.
// Verify a record from contact to rollout, including a rewind and cold reload.
import assert from 'node:assert/strict';
import { copyFileSync, constants, mkdirSync, mkdtempSync, rmSync } from 'node:fs';
import { join } from 'node:path';
import { tmpdir } from 'node:os';
import { call, cartPath, openCart, ROOT } from './lib/romdev.mjs';
import { checkWorld } from './lib/skybreak-frame.mjs';

const gpu = process.argv[2] || 'webgpu';
const want = k => process.argv.includes('--' + k);
const film = want('video'),
  hidden = want('clean'),
  camera = want('chase') ? 2 : want('shoulder') ? 1 : 0;
const dir = join(ROOT, 'out/skybreak-transfer');
mkdirSync(dir, { recursive: true });
const source = cartPath('skybreak'),
  scratch = mkdtempSync(join(tmpdir(), 'skybreak-transfer-'));
const path = join(scratch, 'skybreak.wasc');
process.env.GROUNDSWELL_CART_DIR = scratch;
const tour = want('tour'),
  midday = want('midday');
const name =
  (midday ? 'day-' : '') +
  (tour ? 'tour-' : '') +
  (hidden ? 'clean' : 'hud') +
  '-' +
  ['helmet', 'shoulder', 'chase'][camera];
const pedal = { south: true };
let cart;
async function play(frames, pad = {}) {
  await call('input', { op: 'set', ports: [pad] }, cart.session);
  await cart.step(frames);
}
async function tap(b) {
  await play(3, { [b]: true });
  await play(3);
}
async function read() {
  return Object.fromEntries(
    Object.entries(await cart.state())
      .filter(([k]) => k.startsWith('game.'))
      .map(([k, v]) => [k.slice(5), v]),
  );
}
async function shoot(label, world = true) {
  const file = join(dir, name + '-' + label + '-' + gpu + '.png');
  await cart.shot(file);
  if (world) checkWorld(file);
}
async function launch(fn) {
  cart = await openCart('skybreak', { gpu, seed: null, tag: 'skybreak-transfer' });
  try {
    await play(16);
    for (const b of ['south', 'left', 'up', 'up']) await tap(b);
    const menu = await read();
    assert.equal(menu.mode, 5);
    assert.equal(menu.route, 6);
    assert.equal(menu.direct, 0);
    assert.ok(menu.memoryPages > 0 && menu.memoryPages < 16384);
    console.log('Memory pages', menu.memoryPages);
    await fn(menu);
  } finally {
    await cart.close();
  }
}
const trace = s => [s.tick, s.x, s.slide, s.distance, s.transferWidth, s.crossing, s.turnBack, s.transfers];
try {
  copyFileSync(source, path, constants.COPYFILE_FICLONE);
  await launch(async menu => {
    assert.equal(menu.bestTransfer, 0);
    for (let i = 0; i < (camera + 3 - menu.camera) % 3; i++) await tap('r');
    if (!!menu.hidden !== hidden) await tap('l');
    if (midday) {
      await tap('west');
      assert.equal((await read()).guide, 1);
      if (!film) await shoot('guide', false);
      await tap('right');
      assert.equal((await read()).sunset, 0);
      assert.equal((await read()).guide, 0);
    }
    const steps = [],
      start = 24;
    let now = start,
      mid;
    await play(start + 1, pedal);
    async function inspect(t) {
      const s = await read();
      console.log(gpu, t, ...trace(s).map(x => Number(x.toFixed(3))), s.bestTransfer, s.newTransfer);
      assert.equal(s.tick, t);
      assert.equal(s.phase, 1);
      assert.equal(s.sunset, +!midday);
      assert.equal(s.trail, 1);
      assert.equal(s.crossing, +((t >= 137 && t < 196) || (t >= 908 && t < 953)));
      assert.equal(s.turnBack, t >= 196 && t < 205 ? t - 195 : t >= 953 && t < 962 ? t - 952 : 0);
      assert.equal(s.transfers, +(t >= 205) + +(t >= 962));
      assert.equal(s.flips, +(t >= 519) + 2 * +(t >= 1275));
      assert.equal(s.whips, +(t >= 953));
      assert.equal(s.hidden, +(hidden || t > 297));
      assert.equal(s.camera, (camera + +(t > 294) + +(t > 676)) % 3);
      assert.equal(s.bestTransfer, t < 205 ? 0 : 392);
      if (t === 161) mid = trace(s);
      if (t === 205) {
        assert.equal(s.newTransfer, 1);
        assert.ok(s.transferGain > 1);
      }
      if (!film) await shoot(t);
    }
    async function to(t, pad = pedal, snap = true) {
      const frames = t - now;
      assert.ok(frames > 0);
      if (film) steps.push({ frames, input: { ports: [pad] } });
      else {
        await play(frames, pad);
        if (snap) await inspect(t);
      }
      now = t;
    }
    await to(72, pedal, false);
    for (const t of [118, 128]) await to(t, { ...pedal, right: true, down: true });
    await to(136, { ...pedal, left: true, down: true });
    await to(137, { ...pedal, left: true, west: true, down: true });
    for (const t of [148, 161, 176, 190]) await to(t);
    for (const t of [195, 196, 202, 204, 205, 213]) await to(t, { ...pedal, right: true });
    for (const t of [242, 294]) await to(t);
    if (tour) {
      // Follow the first rider off the saddle, link a whip to the next
      // transfer, then turn twice over the outside line at the fork.
      await to(297, { ...pedal, r: true, l: !hidden }, false);
      for (const t of [349, 414, 436]) await to(t);
      await to(440, { ...pedal, west: true }, false);
      await to(451);
      await to(452, { ...pedal, left: true, up: true }, false);
      for (const t of [467, 475, 482, 497]) await to(t, { ...pedal, up: true });
      await to(516);
      await to(534, { ...pedal, down: true });
      await to(676);
      await to(679, { ...pedal, r: true }, false);
      await to(826);
      await to(898, { ...pedal, right: true, down: true });
      await to(907, { ...pedal, left: true, down: true });
      await to(908, { ...pedal, left: true, down: true, west: true }, false);
      for (const t of [920, 929]) await to(t, { ...pedal, left: true, north: true });
      await to(946);
      for (const t of [953, 962, 965]) await to(t, { ...pedal, right: true });
      await to(1110);
      await to(1161, { ...pedal, left: true });
      await to(1164, { ...pedal, left: true, west: true }, false);
      await to(1166, { ...pedal, left: true }, false);
      await to(1167, { ...pedal, left: true, up: true }, false);
      await to(1180, { ...pedal, up: true });
      await to(1183, { ...pedal, up: true, west: true }, false);
      for (const t of [1196, 1209, 1225, 1238]) await to(t, { ...pedal, up: true });
      await to(1265);
      await to(1286, { ...pedal, down: true });
      await to(1464);
    }
    if (film) {
      await call(
        'frame',
        { op: 'video', steps, frames: now - start, path: join(dir, name + '-' + gpu + '.mp4') },
        cart.session,
      );
      await inspect(now);
      return;
    }
    if (tour) return;
    await play(22, { ...pedal, l: true });
    const last = await read();
    assert.equal(last.replay, 1);
    assert.equal(last.tick, 315);
    await play(52, { north: true });
    await play(2);
    const back = await read();
    assert.deepEqual(trace(back), mid);
    await tap('r');
    await tap('r');
    await tap('l');
    assert.deepEqual(trace(await read()), mid);
    await shoot('side');
  });
  if (!film)
    await launch(async menu => {
      assert.equal(menu.bestTransfer, 392);
      await shoot('saved', false);
      await tap('north');
      assert.equal((await read()).bestTransfer, 0);
      await tap('north');
      assert.equal((await read()).bestTransfer, 392);
      console.log('Transfer saved and reloaded. Direct steering kept its own record.');
    });
} finally {
  rmSync(scratch, { force: true, recursive: true });
}
