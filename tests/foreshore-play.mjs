import { mkdirSync, readFileSync } from 'node:fs';
import assert from 'node:assert/strict';
import { openCart, ROOT, call } from './lib/romdev.mjs';
const dir = ROOT + '/out/gate/foreshore';
mkdirSync(dir, { recursive: true });
const gallery = process.argv.includes('--gallery');
const hosts = process.argv.slice(2).filter((name) => !name.startsWith('--'));
for (const gpu of hosts.length ? hosts : ['webgpu', 'gl']) {
  const h = await openCart('foreshore', { gpu, seed: 12, tag: 'foreshore' });
  const play = async (frames, buttons = {}) => {
    await call('input', { op: 'set', ports: [buttons] }, h.session);
    await h.step(frames);
  };
  const shot = async (name) => {
    const s = await h.state();
    console.log(name, s['game.phase'], s['game.ticks']);
    assert.equal(s['game.phase'], { title: 0, crash: 4, finish: 2 }[name] ?? 1);
    await h.shot(dir + '/' + name + '-' + gpu + '.png');
  };
  try {
    await play(15);
    await shot('title');
    await play(38, { south: true });
    await shot('tuck');
    await play(35, {});
    await shot('coast');
    await play(15, { west: true, right: true });
    await shot('slide');
    await play(111, { right: true });
    await shot('crash');
    await play(10, { south: true });
    await shot('retry');
    await play(4, { east: true });
    await play(3);
    await play(1, { south: true });
    const inputs = readFileSync(ROOT + '/tests/foreshore.inputs', 'utf8')
      .trim()
      .split('\n');
    let i = 0;
    for (const [name, to] of [
      ['pass', 45],
      ['cliff', 104],
      ['bend', 169],
      ['sprint', 278],
      ['finish', inputs.length],
    ]) {
      if (gallery && to > 104) break;
      let frame = h.frame + 1;
      const entries = [];
      while (i < to) {
        const [direction, slide] = inputs[i++].split(' ').map(Number);
        const buttons = ['south'];
        if (direction) buttons.push(direction < 0 ? 'left' : 'right');
        if (slide) buttons.push('west');
        entries.push({ frame, until: frame + 6, buttons });
        frame += 6;
      }
      await h.timeline(entries, frame - 1);
      await shot(name);
    }
    if (gpu === 'webgpu') {
      await play(4, { east: true });
      await play(3);
      await call(
        'frame',
        {
          op: 'video',
          frames: 160,
          steps: [
            { frames: 82, input: { ports: [{ south: true }] } },
            { frames: 12, input: { ports: [{ west: true, right: true }] } },
            { frames: 66, input: { ports: [{ south: true }] } },
          ],
          path: dir + '/ride.mp4',
        },
        h.session,
      );
    }
  } finally {
    await h.close();
  }
}
