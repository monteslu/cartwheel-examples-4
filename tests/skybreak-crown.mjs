// The same start, menus, inputs and cameras used for the gallery. Rebuild
// the recorded lines with skybreak-rules.sh --inputs 6, --flow 6 and --outside.
import assert from 'node:assert/strict';
import { mkdirSync, readFileSync } from 'node:fs';
import { call, openCart, ROOT } from './lib/romdev.mjs';

const dir = ROOT + '/out/gate/skybreak';
mkdirSync(dir, { recursive: true });
const flag = key => process.argv.includes('--' + key);
const flow = flag('flow'), outside = flag('outside');
assert.ok(!outside || !flow);
const lens = flag('chase') ? 2 : flag('shoulder') ? 1 : 0;
const gpu = process.argv[2] || 'webgpu';
const base = 'crown' + (flow ? '-flow' : outside ? '-outside' : '');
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
  console.log(name, ...['phase', 'tick', 'route', 'camera', 'gates', 'centres', 'cleared', 'distance', 'x', 'outsideGates', 'outsideBoost']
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
  if (flag('full')) {
    assert.ok(outside && !flag('hud') && lens === 0);
    const race = tape + '.'.repeat(102);
    const breaks = [0, 354, 735, 1269, 1846, 2542, 3285, race.length];
    const visible = [false, true, true, false, false, false, true];
    // Each change of camera and display is a normal button press
    // inside the same race. Keep held steering and jumping intact.
    for (let i = 0; i < visible.length; ++i) {
      const source = race.slice(breaks[i], breaks[i + 1]);
      const start = steps(source.slice(0, 3));
      if (i) for (const step of start) {
        step.input.ports[0].r = true;
        step.input.ports[0].l = visible[i - 1] !== visible[i];
      }
      await call('frame', { op: 'video', frames: source.length,
        steps: [...start, ...steps(source.slice(3))],
        path: dir + '/crown-run-' + gpu + '-' + i + '.mp4' }, h.session);
      const s = await h.state();
      console.log('segment', i, s['game.tick'], s['game.gates'], s['game.outsideGates']);
      assert.equal(s['game.camera'], i % 3);
      assert.equal(s['game.hidden'], visible[i] ? 0 : 1);
      if (i < visible.length - 1) {
        assert.equal(s['game.phase'], 1);
        assert.equal(s['game.tick'], breaks[i + 1] - 1);
      } else {
        assert.equal(s['game.phase'], 2);
        assert.equal(s['game.outsideGates'], 6);
        assert.equal(s['game.gates'], 31);
        assert.equal(s['game.cleared'], 14);
      }
    }
  } else if (flag('video')) {
    const frames = outside ? 624 : 780;
    const from = outside ? 335 : 0;
    if (from) await line(0, from);
    await call('frame', { op: 'video', frames, steps: steps(tape.slice(from, from + frames)),
      path: dir + '/' + prefix + '-' + gpu + '.mp4' }, h.session);
    const s = await h.state();
    assert.equal(s['game.tick'], from + frames - 1);
    assert.equal(s['game.phase'], 1);
    assert.ok(s['game.cleared'] >= 2);
    if (outside) assert.equal(s['game.outsideGates'], 2);
  } else {
    // Follow the sun along two wet channels at ground level and
    // across the landing. Step over the bright stretch in the lower bowl.
    const sample = flag('soil') ? [161, 327, 371, 385, 387, 415, 446, 448, 479, 576, 612, 620, 626, 634, 648, 659, 785,
      1773, 1786, 1792, 1798, 1804, 1810, 1821] : outside
      ? (flag('finish') ? [478, 857, 1257, 2010, 2741, 3604, 3670, tape.length]
        : [367, 388, 410, 430, 450, 468, 481, 501, 528, 555, 740, 795, 824, 866, 901])
      : flag('finish') ? [920, 1295, 1570, 1875, 2230, 2498, 2840, 3169, 3604, tape.length]
      : [24, 58, 102, 134, 161, 178, 189, 202, 216, 249, 328, 448, 591, 755];
    let frame = 0;
    for (const stop of sample) {
      await line(frame, stop);
      const s = await shot(stop - 1);
      assert.equal(s['game.tick'], stop - 1);
      assert.equal(s['game.phase'], stop === tape.length ? 2 : 1);
      if (outside && flag('finish') && stop < 3670) {
        assert.equal(s['game.outsideGates'], sample.indexOf(stop) + 1);
        assert.ok(s['game.x'] < -3);
        assert.ok(s['game.outsideBoost'] >= 60);
      }
      frame = stop;
    }
    if (flag('finish')) {
      const end = await h.state();
      assert.equal(end['game.gates'], 31);
      assert.equal(end['game.outsideGates'], outside ? 6 : 0);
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
