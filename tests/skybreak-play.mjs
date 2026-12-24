import { mkdirSync, readFileSync } from 'node:fs';
import assert from 'node:assert/strict';
import { openCart, ROOT, call } from './lib/romdev.mjs';
const dir = ROOT + '/out/gate/skybreak';
mkdirSync(dir, { recursive: true });
const gallery = process.argv.includes('--gallery');
const backends = process.argv.slice(2).filter((arg) => !arg.startsWith('--'));
const vertigo = process.argv.includes('--vertigo');
if (gallery && vertigo) throw new Error('Choose either --vertigo or --gallery.');
for (const gpu of vertigo
  ? ['webgpu']
  : backends.length
    ? backends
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
    const replay = async (from, to, name) => {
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
    };
    if (!gallery) {
      await replay(0, inputs.length, vertigo ? 'summit-finish' : 'finish');
      const finish = await h.state();
      console.log('gates', finish['game.gates']);
      assert.equal(finish['game.phase'], 2);
      assert.equal(finish['game.gates'], vertigo ? 59 : 23);
      assert.equal(finish['game.cleared'], vertigo ? 30 : 8);
      if (vertigo) continue;
      await play(3, { east: true });
      await play(3);
    }
    await replay(0, 189, 'gate');
    await replay(189, 362, 'descent');
    await replay(362, 507, 'orbit');
    await play(3, { east: true });
    await play(165, { south: true });
    await shot('approach');
    await play(35, { south: true });
    assert.equal(await shot('washout'), 4);
    assert.equal((await h.state())['game.missed'], 1);
    await play(64);
    await shot('missed');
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
    await play(23, { south: true });
    await shot('ember');
    await play(3, { east: true });
    await play(3);
    await play(3, { right: true });
    await shot('third');
    if (gpu === 'webgpu')
      await call(
        'frame',
        {
          op: 'video',
          frames: 304,
          steps: [
            { frames: 163, input: { ports: [{ south: true }] } },
            { frames: 3, input: { ports: [{ south: true, west: true }] } },
            { frames: 138, input: { ports: [{ south: true }] } },
          ],
          path: dir + '/ride.mp4',
        },
        h.session,
      );
  } finally {
    await h.close();
  }
}
