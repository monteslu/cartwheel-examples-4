// One approach in the first person. Pull, release, lift and set down.
// Keep the display clear so the fingertips and metalwork can be compared.
import assert from 'node:assert/strict';
import { mkdirSync } from 'node:fs';
import { readPng } from './lib/png.mjs';
import { call, openCart, ROOT } from './lib/romdev.mjs';

const dir = ROOT + '/out/gate/skybreak';
mkdirSync(dir, { recursive: true });
const gpu = process.argv[2] || 'webgpu';
// The orange insert on the right index finger foreshortens as
// it curls around the lever. Check the rendered movement as well
// as the input value, so a missing shader or a rigid glove fails.
function fingertip(path) {
  const { w, h, rgb } = readPng(path);
  assert.equal(w, 1920);
  assert.equal(h, 1080);
  let count = 0, y = 0;
  for (let j = 670; j < h; j++) {
    for (let i = 1300; i < 1740; i++) {
      const k = 3 * (j * w + i);
      const r = rgb[k];
      if (r > 100 && r > 1.8 * rgb[k + 1] && r > 1.7 * rgb[k + 2]) {
        count++;
        y += j;
      }
    }
  }
  return { count, center: y / count };
}

function inspect([open, bite, braking, released, raised, down]) {
  assert.ok(open.count > 1100 && braking.count > 500, 'Missing finger');
  assert.ok(bite.count < open.count * .91 && braking.count < bite.count * .91, 'Rigid finger');
  assert.ok(released.count > braking.count * 1.4, 'Lever stuck');
  assert.ok(raised.center + 46 < released.center && raised.center + 60 < down.center, 'Fixed handlebar');
}

const h = await openCart('skybreak', { gpu, seed: 42, tag: 'skybreak' });
const move = async (frames, input = {}) => {
  await call('input', { op: 'set', ports: [input] }, h.session);
  await h.step(frames);
};
const shot = async name => {
  const s = await h.state();
  assert.equal(s['game.camera'], 0);
  assert.equal(s['game.hidden'], 1);
  assert.equal(s['game.phase'], 1);
  console.log(name, s['game.tick'], s['game.brakePull'], s['game.frontLift'], s['game.distance']);
  await h.shot(dir + '/levers-' + name + '-' + gpu + '.png');
  return s['game.brakePull'];
};
try {
  await move(15);
  await move(3, { south: true });
  await move(3);
  await move(3, { l: true });
  await move(3);
  const pedal = { south: true };
  const pressure = { north: true, south: true };
  const lift = { up: true, south: true };
  const sequence = [[47, pedal], [2, pressure], [12, pressure], [22, pedal], [28, lift], [20, pedal]];
  if (process.argv.includes('--video')) {
    const steps = sequence.map(([frames, input]) => ({ frames, input: { ports: [input] } }));
    await call('frame', { op: 'video', frames: steps.reduce((n, s) => n + s.frames, 0),
      steps, path: dir + '/levers-' + gpu + '.mp4' }, h.session);
  } else {
    const marks = ['open', 'bite', 'braking', 'released', 'raised', 'down'];
    const values = [];
    for (const [i, [frames, input]] of sequence.entries()) {
      await move(frames, input);
      values.push(await shot(marks[i]));
    }
    assert.equal(values[0], 0);
    assert.ok(values[1] > .4 && values[1] < .8);
    assert.ok(values[2] > .98);
    assert.ok(values[3] < .01);
    assert.equal(values[4], 0);
    assert.equal(values[5], 0);
    const glove = marks.map(m => fingertip(dir + '/levers-' + m + '-' + gpu + '.png'));
    inspect(glove);
    assert.throws(() => inspect(glove.map(() => glove[0])), /Rigid finger/);
  }
} finally {
  await h.close();
}
