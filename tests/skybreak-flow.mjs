// Route choice, one-button and precise lines use the same cartridge.
// Regenerate the perfect line with tests/skybreak-rules.sh --flow.
import assert from 'node:assert/strict';
import { mkdirSync, readFileSync } from 'node:fs';
import { call, openCart, ROOT } from './lib/romdev.mjs';

const dir = ROOT + '/out/gate/skybreak';
mkdirSync(dir, { recursive: true });
const tape = '.' + readFileSync(ROOT + '/tests/skybreak-flow.inputs', 'utf8').trim();
const gpu = process.argv[2] || 'webgpu';
const h = await openCart('skybreak', { gpu, seed: 42, tag: 'skybreak' });
const ride = { south: true }, routes = { east: true };
const play = async (frames, buttons = {}) => {
  await call('input', { op: 'set', ports: [buttons] }, h.session);
  await h.step(frames);
};
const press = async (buttons) => {
  await play(3, buttons);
  await play(4);
};
const shot = async (name) => {
  await h.shot(dir + '/flow-' + name + '-' + gpu + '.png');
  const state = await h.state();
  console.log(name, ...['tick', 'phase', 'mode', 'centres', 'streak', 'cleared', 'autoJumps', 'flowBest']
    .map(k => state['game.' + k]));
  return state;
};
const steps = line => Array.from(line.matchAll(/(.)\1*/g), ([run]) => ({
  frames: run.length, input: { ports: [{ ...ride, left: run[0] === 'L', right: run[0] === 'R' }] },
}));
const line = async (start, end) => {
  let cursor = h.frame;
  const entries = steps(tape.slice(start, end)).map(({ frames, input }) => {
    const frame = cursor;
    cursor += frames;
    const buttons = Object.keys(input.ports[0]).filter(b => input.ports[0][b]);
    return { frame, until: cursor, buttons };
  });
  await h.timeline(entries, cursor);
};

try {
  await play(15);
  await press(ride);
  assert.equal((await shot('choices'))['game.mode'], 0);
  await press({ up: true });
  const start = await shot('menu');
  assert.equal(start['game.mode'], 2);
  if (process.argv.includes('--finish')) {
    await line(0, tape.length);
    const finish = await shot('finish');
    assert.equal(finish['game.phase'], 2);
    assert.equal(finish['game.tick'], tape.length - 1);
    assert.equal(finish['game.longest'], 23);
    assert.equal(finish['game.centres'], 23);
    assert.equal(finish['game.cleared'], 8);
    assert.equal(finish['game.flowBest'], 23);
    for (const field of ['game.cloudspireBest', 'game.bestPoints'])
      assert.equal(finish[field], start[field]);
  } else if (process.argv.includes('--video')) {
    const frames = 480;
    await call('frame', { op: 'video', frames, steps: steps(tape.slice(0, frames)),
      path: dir + '/flow-' + gpu + '.mp4' }, h.session);
    const state = await h.state();
    assert.equal(state['game.phase'], 1);
    assert.ok(state['game.streak'] >= 3);
  } else {
    await play(218, ride);
    const coast = await shot('coast');
    assert.equal(coast['game.flow'], 1);
    assert.equal(coast['game.autoJumps'], 1);
    assert.equal(coast['game.cleared'], 1);
    await press(routes);
    await line(0, 135);
    await shot('aim');
    await line(135, 199);
    const leap = await shot('first');
    assert.equal(leap['game.centres'], 1);
    await line(199, 460);
    const triple = await shot('streak');
    assert.ok(triple['game.streak'] >= 3);
    await play(25, { ...ride, l: true });
    assert.equal((await h.state())['game.replay'], 1);
    await play(2);
    await press(ride);
    assert.equal((await h.state())['game.replay'], 0);
    await play(150, { ...ride, left: true });
    const crashed = await shot('fall');
    assert.equal(crashed['game.phase'], 4);
    await play(4); // Release Pedal before the fresh retry press.
    await press(ride);
    const next = await h.state();
    assert.equal(next['game.flow'], 1);
    assert.equal(next['game.centres'], 0);
    assert.equal(next['game.streak'], 0);
    assert.equal(next['game.flowBest'], start['game.flowBest']);
    await press(routes);
    await press({ down: true });
    assert.equal((await h.state())['game.mode'], 0);
    await play(222, ride);
    assert.equal((await h.state())['game.missed'], 1);
  }
} finally {
  await h.close();
}
