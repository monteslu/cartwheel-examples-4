// The same start, menus, inputs and cameras used for the gallery. Rebuild
// the recorded lines with skybreak-rules.sh --inputs 6 and --flow 6.
import assert from 'node:assert/strict';
import { mkdirSync, readFileSync } from 'node:fs';
import { call, openCart, ROOT } from './lib/romdev.mjs';

const dir = ROOT + '/out/gate/skybreak';
mkdirSync(dir, { recursive: true });
const flag = key => process.argv.includes('--' + key);
const flow = flag('flow');
const lens = flag('chase') ? 2 : flag('shoulder') ? 1 : 0;
const gpu = process.argv[2] || 'webgpu';
const base = 'crown' + (flow ? '-flow' : '');
const prefix = base + ['-helmet', '-shoulder', '-chase'][lens];
const tape = '.' + readFileSync(ROOT + '/tests/skybreak-' + base + '.inputs', 'utf8').trim();
const h = await openCart('skybreak', { gpu, seed: 42, tag: 'skybreak' });
const play = async (frames, input = {}) => {
  await call('input', { op: 'set', ports: [input] }, h.session);
  await h.step(frames);
};
const shot = async name => {
  await h.shot(dir + '/' + prefix + '-' + name + '-' + gpu + '.png');
  const s = await h.state();
  console.log(name, ...['phase', 'tick', 'route', 'camera', 'gates', 'centres', 'cleared', 'distance']
    .map(k => s['game.' + k]));
  return s;
};
const tap = async input => {
  await play(3, input);
  await play(3);
};
const steps = line => Array.from(line.matchAll(/(.)\1*/g), ([run]) => ({
  frames: run.length,
  input: { ports: [{ south: true, left: /[Ll]/.test(run), right: /[Rr]/.test(run), west: /[lr_]/.test(run) }] },
}));
const line = async (from, to) => {
  let cursor = h.frame;
  const entries = steps(tape.slice(from, to)).map(({ frames, input }) => {
    const frame = cursor;
    cursor += frames;
    const buttons = Object.keys(input.ports[0]).filter(k => input.ports[0][k]);
    return { frame, until: cursor, buttons };
  });
  await h.timeline(entries, cursor);
};

try {
  await play(15);
  await tap({ south: true });
  await tap({ left: true });
  if (flow) await tap({ up: true });
  for (let i = 0; i < lens; i++) await tap({ r: true });
  if (!flag('hud')) await tap({ l: true });
  const start = await shot('menu');
  assert.equal(start['game.route'], 6);
  assert.equal(start['game.mode'], flow ? 2 : 0);
  assert.equal(start['game.camera'], lens);
  if (flag('video')) {
    const frames = 780;
    await call('frame', { op: 'video', frames, steps: steps(tape.slice(0, frames)),
      path: dir + '/' + prefix + '-' + gpu + '.mp4' }, h.session);
    const s = await h.state();
    assert.equal(s['game.tick'], frames - 1);
    assert.equal(s['game.phase'], 1);
    assert.ok(s['game.cleared'] >= 2);
  } else {
    const sample = flag('finish') ? [920, 1295, 1570, 1875, 2230, 2498, 2840, 3169, 3604, tape.length]
      : [24, 58, 102, 134, 161, 178, 189, 202, 216, 249, 328, 448, 591, 755];
    let frame = 0;
    for (const stop of sample) {
      await line(frame, stop);
      const s = await shot(stop - 1);
      assert.equal(s['game.tick'], stop - 1);
      assert.equal(s['game.phase'], stop === tape.length ? 2 : 1);
      frame = stop;
    }
    if (flag('finish')) {
      const end = await h.state();
      assert.equal(end['game.gates'], 31);
      assert.equal(end['game.cleared'], 14);
      if (flow) {
        assert.equal(end['game.centres'], 31);
        assert.equal(end['game.crownFlow'], 31);
      } else {
        assert.ok(end['game.crownBest'] > 0 && end['game.crownBest'] <= tape.length - 1);
      }
      for (const key of ['cloudspireBest', 'flowBest', 'bestPoints', flow ? 'crownBest' : 'crownFlow'])
        assert.equal(end['game.' + key], start['game.' + key]);
    }
  }
} finally {
  await h.close();
}
