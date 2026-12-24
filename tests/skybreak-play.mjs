import { mkdirSync, readFileSync } from 'node:fs';
import assert from 'node:assert/strict';
import { openCart, ROOT, call } from './lib/romdev.mjs';
const dir = ROOT + '/out/gate/skybreak';
mkdirSync(dir, { recursive: true });
const vertigo = process.argv.includes('--vertigo');
for (const gpu of vertigo
  ? ['webgpu']
  : process.argv.length > 2
    ? process.argv.slice(2)
    : ['webgpu', 'gl']) {
  const h = await openCart('skybreak', { gpu, seed: 42, tag: 'skybreak' });
  const shot = async (name) => {
    await h.shot(dir + '/' + name + '-' + gpu + '.png');
    const s = await h.state();
    console.log(name, s['game.phase'], s['game.tick'], s['game.route']);
    return s['game.phase'];
  };
  const play = async (frames, buttons = {}) => {
    await call('input', { op: 'set', ports: [buttons] }, h.session);
    await h.step(frames);
  };
  try {
    await play(15);
    assert.equal(await shot(vertigo ? 'vertigo-start' : 'launch'), 0);
    if (vertigo) {
      await play(3, { left: true });
      await play(3);
      assert.equal((await h.state())['game.route'], 2);
    }
    const inputs =
      '.' +
      readFileSync(
        ROOT +
          (vertigo
            ? '/tests/skybreak-vertigo.inputs'
            : '/tests/skybreak.inputs'),
        'utf8',
      ).trim();
    for (const [from, to, name] of vertigo
      ? [[0, inputs.length, 'summit-finish']]
      : [
          [0, 189, 'gate'],
          [189, 362, 'descent'],
          [362, 507, 'orbit'],
          [507, inputs.length, 'finish'],
        ]) {
      let frame = h.frame + 1;
      const entries = [];
      for (const [run] of inputs.slice(from, to).matchAll(/(.)\1*/g)) {
        const buttons = ['south'];
        if (/[lL]/.test(run)) buttons.push('left');
        if (/[rR]/.test(run)) buttons.push('right');
        if (/[lr_]/.test(run)) buttons.push('west');
        entries.push({ frame, until: frame + run.length, buttons });
        frame += run.length;
      }
      await h.timeline(entries, frame - 1);
      assert.equal(await shot(name), name.endsWith('finish') ? 2 : 1);
    }
    const finish = await h.state();
    console.log('gates', finish['game.gates']);
    assert.equal(finish['game.phase'], 2);
    assert.equal(finish['game.gates'], vertigo ? 59 : 23);
    if (vertigo) continue;
    await play(3, { east: true });
    await play(3);
    await play(24, { south: true });
    assert.equal(await shot('chase'), 1);
    await play(29, { south: true, west: true });
    await shot('jump');
    await play(59, { south: true });
    await shot('city');
    await play(60, { right: true });
    assert.equal(await shot('edge'), 4);
    await play(22);
    await shot('fall');
    await play(52);
    await shot('retry');
    await play(3, { south: true });
    assert.equal((await h.state())['game.phase'], 1);
    await play(3, { east: true });
    await play(3, { right: true });
    await shot('second');
    await play(3);
    await play(3, { right: true });
    await shot('third');
    if (gpu === 'webgpu')
      await call(
        'frame',
        {
          op: 'video',
          frames: 304,
          steps: [{ frames: 304, input: { ports: [{ south: true }] } }],
          path: dir + '/ride.mp4',
        },
        h.session,
      );
  } finally {
    await h.close();
  }
}
