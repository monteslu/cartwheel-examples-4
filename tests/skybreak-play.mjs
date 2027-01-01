import { mkdirSync, readFileSync } from 'node:fs';
import assert from 'node:assert/strict';
import { openCart, ROOT, call } from './lib/romdev.mjs';
import { readPng } from './lib/png.mjs';

// The HUD still renders when the 3D pass fails. Check the unobstructed
// middle of the view for actual terrain detail on both backends.
function checkTerrain(file) {
  const { w, h, rgb } = readPng(file);
  if (file.includes('/launch-')) {
    // Cloudspire opens onto the sky to the left of the uphill face.
    let sky = 0;
    const y = Math.floor(h * .12);
    for (let x = Math.floor(w * .03); x < w * .27; x++) {
      const i = (y * w + x) * 3;
      sky += rgb[i + 2] - rgb[i];
    }
    assert.ok(sky > w * 5, `Missing sky above the start in ${file}`);
  }
  let samples = 0, edges = 0;
  for (let y = Math.floor(h * .42); y < h * .63; y += 5) {
    for (let x = Math.floor(w * .2); x < w * .8; x += 5) {
      const i = (y * w + x) * 3;
      if (Math.abs(rgb[i + 1] - rgb[i + 16]) > 5) edges++;
      samples++;
    }
  }
  assert.ok(edges > samples * .05, `Missing terrain detail in ${file}`);
}

// Check the riding surface below the skyline, clear of the cockpit and HUD.
// A missing ridge shadow or a permanently shaded climb loses this contrast.
function trailLight(file) {
  const { w, h, rgb } = readPng(file);
  // At takeoff the rider should clear the peaks. The sky between
  // the prompt and the rider becomes rock if the renderer recomposes
  // the valley matrix and drops its off-axis projection.
  if (file.includes('/crest-')) {
    let sky = 0, area = 0;
    for (let y = Math.floor(.21 * h); y < .29 * h; y += 3) {
      for (let x = Math.floor(.30 * w); x < .425 * w; x += 3) {
        const i = (y * w + x) * 3;
        if (rgb[i + 2] > 211 && rgb[i + 2] - rgb[i] > 64) sky++;
        area++;
      }
    }
    assert.ok(sky > area * .6, `Skyline too high at takeoff in ${file}`);
  }
  let sum = 0, samples = 0;
  for (let y = Math.floor(.54 * h); y < .73 * h; y += 4) {
    for (let x = Math.floor(.29 * w); x < .71 * w; x += 4) {
      const i = (y * w + x) * 3;
      sum += .21 * rgb[i] + .72 * rgb[i + 1] + .07 * rgb[i + 2];
      samples++;
    }
  }
  return sum / samples;
}

const dir = ROOT + '/out/gate/skybreak';
mkdirSync(dir, { recursive: true });
const full = process.argv.includes('--full');
const clean = full || process.argv.includes('--clean');
const helmet = clean || process.argv.includes('--helmet');
const gallery = process.argv.includes('--gallery');
const lower = process.argv.includes('--lower');
const scenery = lower || process.argv.includes('--scenery');
const backends = process.argv.slice(2).filter((arg) => !arg.startsWith('--'));
const vertigo = process.argv.includes('--vertigo');
const maps = process.argv.includes('--maps');
const views = process.argv.includes('--views');
const attract = process.argv.includes('--attract');
const recovery = process.argv.includes('--recovery');
const practice = process.argv.includes('--practice');
const banks = process.argv.includes('--banks');
if ([banks, practice, recovery, attract, gallery, scenery, vertigo, maps, views, helmet].filter(Boolean).length > 1)
  throw new Error('Choose one of --vertigo, --scenery, --lower, --gallery, --views, --helmet, --maps, --clean, --attract, --recovery, --practice, --banks or --full.');
for (const gpu of vertigo
  ? ['webgpu']
  : backends.length
    ? backends
    : ['webgpu', 'gl']) {
  const h = await openCart('skybreak', { gpu, seed: 42, tag: 'skybreak' });
  const shot = async (name) => {
    const file = dir + '/' + name + '-' + gpu + '.png';
    await h.shot(file);
    if (['launch', 'shoulder', 'chase-wide', 'gate'].includes(name)) checkTerrain(file);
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
    assert.equal((await h.state())['shell.screen'], 1);
    await shot('title');
    if (attract) {
      await play(3, { down: true });
      await play(3);
      await play(3, { up: true });
      await play(3);
      assert.equal((await h.state())['game.demo'], 0);
      if (gpu === 'webgpu') {
        await call('frame', { op: 'video', frames: 955, steps: [{ frames: 955, input: { ports: [{}] } }],
          path: dir + '/attract-' + gpu + '.mp4' }, h.session);
      } else {
        await play(285);
        assert.equal((await h.state())['game.demo'], 0);
        await play(325);
      }
      await shot('demo');
      const demo = await h.state();
      assert.equal(demo['game.demo'], 1);
      assert.equal(demo['game.trail'], 1);
      assert.equal(demo['game.route'], 6);
      if (gpu === 'webgpu') {
        assert.equal(demo['game.whips'], 1);
        assert.equal(demo['game.trailPumps'], 1);
        await play(3, { start: true });
        await play(6);
        const choice = await h.state();
        assert.equal(choice['shell.screen'], 3);
        assert.equal(choice['game.route'], 6);
        assert.equal(choice['game.mode'], 5);
        assert.equal(choice['game.tick'], 0);
        await shot('demo-trail-ready');
        await play(3, { east: true });
        await play(5);
        assert.equal((await h.state())['shell.screen'], 1);
      } else {
        await play(780);
        assert.equal((await h.state())['game.demo'], 0);
        await play(300);
        assert.equal((await h.state())['game.demo'], 1);
        await play(325);
        const race = await h.state();
        assert.equal(race['game.route'], 0);
        assert.equal(race['game.cleared'], 1);
        await play(765);
        assert.equal((await h.state())['game.demo'], 0);
        await play(300);
        const cupDemo = await h.state();
        assert.equal(cupDemo['game.demo'], 1);
        assert.equal(cupDemo['game.route'], 6);
        assert.equal(cupDemo['game.cup'], 1);
        await play(115);
        await shot('demo-cup');
        await play(3, { south: true });
        await play(6);
        const choice = await h.state();
        assert.equal(choice['shell.screen'], 3);
        assert.equal(choice['game.route'], 6);
        assert.equal(choice['game.mode'], 3);
        assert.equal(choice['game.tick'], 0);
        await play(3, { east: true });
        await play(5);
        assert.equal((await h.state())['shell.screen'], 1);
      }
    }
    await play(3, attract && gpu === 'webgpu' ? { start: true } : { south: true });
    await play(6);
    const ready = await h.state();
    assert.equal(ready['shell.screen'], 3);
    assert.equal(ready['game.demo'], 0);
    assert.equal(ready['game.tick'], 0);
    if (attract) {
      await shot('routes');
      await play(54, { south: true, right: true });
      assert.equal((await h.state())['game.route'], 0);
      assert.equal(await shot('bank-helmet'), 1);
      const high = await h.state();
      assert.ok(high['game.bankHeight'] > .8);
      await play(22, { south: true, left: true });
      const recovered = await h.state();
      assert.equal(recovered['game.phase'], 1);
      assert.ok(recovered['game.x'] < high['game.x']);
      await play(3, { east: true });
      await play(3);
      await play(4, { east: true });
      assert.equal((await h.state())['shell.screen'], 1);
      continue;
    }
    assert.equal(await shot(vertigo ? 'vertigo-start' : 'launch'), 0);
    if (banks) {
      for (let i = 0; i < 2; i++) {
        await play(3, { r: true });
        await play(3);
      }
      for (const side of [1, -1]) {
        const name = side === 1 ? 'cloudspire' : 'narrows';
        const steering = side === 1 ? { right: true } : { left: true };
        if (side < 0) {
          await play(3, { right: true });
          await play(3);
        }
        await play(54, { south: true, ...steering });
        assert.equal(await shot('high-' + name), 1);
        const high = await h.state();
        assert.equal(high['game.route'], side > 0 ? 0 : 1);
        assert.ok(side * high['game.x'] > 2.35 && high['game.bankHeight'] > .8);
        assert.ok(side * high['game.bankRoll'] > .4);
        await play(48, { south: true });
        assert.equal(await shot('return-' + name), 1);
        const back = await h.state();
        assert.ok(back['game.bankHeight'] < .18 && back['game.distance'] > high['game.distance'] + 5);
        await play(3, { east: true });
        await play(3);
        if (gpu === 'webgpu') {
          const steps = [[30, {}], [54, { south: true, ...steering }], [75, { south: true }]]
            .map(([frames, buttons]) => ({ frames, input: { ports: [buttons] } }));
          await call('frame', { op: 'video', frames: 159, steps,
            path: dir + '/bank-' + name + '.mp4' }, h.session);
          assert.equal((await h.state())['game.phase'], 1);
          await play(3, { east: true });
          await play(3);
        }
      }
      continue;
    }
    if (recovery) {
      // Miss the first jump, take the checkpoint, wait, then clear it.
      const steps = [
        [200, { south: true }], [120, {}], [3, { west: true }], [70, {}],
        [69, { south: true }], [11, { south: true, left: true }], [27, { south: true }],
        [3, { west: true, south: true }], [82, { south: true }],
      ].map(([frames, buttons]) => ({ frames, input: { ports: [buttons] } }));
      const frames = steps.reduce((sum, step) => sum + step.frames, 0);
      await call('frame', { op: 'video', frames, steps, path: dir + '/recovery-' + gpu + '.mp4' }, h.session);
      const result = await h.state();
      assert.equal(result['game.practice'], 1);
      assert.equal(result['game.gates'], 1);
      assert.equal(result['game.cleared'], 1);
      assert.equal(result['game.phase'], 1);
      continue;
    }
    if (views) {
      // Compare identical launches at three stick deflections and full pad input.
      const sampleLean = async (input) => {
        await play(4, { south: true });
        await play(8, { south: true, ...input });
        const lean = (await h.state())['game.lean'];
        await play(3, { north: true });
        assert.ok((await h.state())['game.fork'] > 0);
        await play(3, { east: true });
        await play(3);
        return lean;
      };
      const centre = await sampleLean({ axes: { lx: .08 } });
      const slight = await sampleLean({ axes: { lx: .33 } });
      const firm = await sampleLean({ axes: { lx: .8 } });
      const full = await sampleLean({ right: true });
      console.log('lean', centre, slight, firm, full);
      assert.ok(centre === 0 && slight > 0 && slight < firm && firm < full);
      const camera = async (mode, riding = true) => {
        await play(3, { r: true, south: riding });
        await play(3, { south: riding });
        assert.equal((await h.state())['game.camera'], mode);
      };
      await camera(1, false);
      await play(25, { south: true });
      await shot('shoulder');
      await camera(2);
      await shot('chase-wide');
      await camera(0);
      await camera(1);
      await camera(2);
      await play(77, { south: true });
      await play(11, { south: true, left: true });
      await play(26, { south: true });
      await shot('takeoff');
      await play(3, { south: true, west: true });
      await play(6, { south: true });
      await play(10, { south: true, west: true });
      await shot('spin');
      assert.equal((await h.state())['game.spin'], 1);
      await play(32, { south: true });
      await shot('land');
      assert.ok((await h.state())['game.fork'] > 0);
      assert.equal((await h.state())['game.tricks'], 1);
      await play(3, { east: true });
      await play(3);
      assert.equal((await h.state())['game.camera'], 2);
      await camera(0, false);
      await camera(1, false);
      await play(85, { south: true });
      await play(8, { north: true });
      assert.equal(await shot('braking'), 1);
      assert.ok((await h.state())['game.fork'] > .04);
      await play(3, { east: true });
      await play(3);
      if (gpu === 'webgpu') {
        await call('frame', {
          op: 'video', frames: 220, steps: [
            { frames: 100, input: { ports: [{ south: true }] } },
            { frames: 3, input: { ports: [{ south: true, r: true }] } },
            { frames: 23, input: { ports: [{ south: true }] } },
            { frames: 11, input: { ports: [{ south: true, left: true }] } },
            { frames: 26, input: { ports: [{ south: true }] } },
            { frames: 3, input: { ports: [{ south: true, west: true }] } },
            { frames: 6, input: { ports: [{ south: true }] } },
            { frames: 3, input: { ports: [{ south: true, west: true }] } },
            { frames: 45, input: { ports: [{ south: true }] } },
          ], path: dir + '/cameras.mp4',
        }, h.session);
      }
      continue;
    }
    if (maps) {
      for (const [i, name] of ['crown', 'frost', 'mesa', 'tide'].entries()) {
        await play(3, { left: true });
        await play(3);
        assert.equal((await h.state())['game.route'], 6 - i);
        assert.equal(await shot(name + '-select'), 0);
        await play(24, { south: true });
        assert.equal(await shot(name), 1);
        await play(88, { south: true });
        assert.equal(await shot(name + '-drop'), 1);
        if (gpu === 'webgpu')
          await call('frame', {
            op: 'video', frames: 130,
            steps: [{ frames: 130, input: { ports: [{ south: true }] } }],
            path: dir + '/' + name + '.mp4',
          }, h.session);
        await play(95, { south: true });
        assert.equal((await h.state())['game.phase'], 4);
        await play(72);
        await play(3, { south: true });
        assert.equal((await h.state())['game.phase'], 1);
        await play(3, { east: true });
        await play(3);
      }
      continue;
    }
    if (vertigo) {
      await play(3, { right: true });
      await play(3);
      await play(3, { right: true });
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
    if (helmet) {
      assert.equal((await h.state())['game.hidden'], 0);
      if (clean) {
        await play(3, { l: true });
        await play(3);
        assert.equal((await h.state())['game.hidden'], 1);
      }
      const recordSteps = (input, cycle = false, hud = false) => {
        let offset = 0;
        const steps = [];
        for (const [run] of input.matchAll(/(.)\1*/g)) {
          const buttons = { south: true, left: /[lL]/.test(run), right: /[rR]/.test(run), west: /[lr_]/.test(run) };
          // A camera change can fall inside a long steering input.
          const held = cycle ? Math.min(run.length, Math.max(0, 3 - offset)) : 0;
          if (held) steps.push({ frames: held, input: { ports: [{ ...buttons, r: true, l: hud }] } });
          if (held < run.length) steps.push({ frames: run.length - held, input: { ports: [buttons] } });
          offset += run.length;
        }
        return steps;
      };
      if (full) {
        // Preserve one race across the four captures, including the finish screen.
        const race = inputs + '.'.repeat(100);
        const splits = [0, 900, 1660, 2400, race.length];
        for (let i = 0; i < splits.length - 1; i++) {
          const segment = race.slice(splits[i], splits[i + 1]);
          await call('frame', {
            op: 'video', frames: segment.length, steps: recordSteps(segment, i > 0, i === 3),
            path: dir + '/run-' + gpu + '-' + i + '.mp4',
          }, h.session);
          const state = await h.state();
          assert.equal(state['game.camera'], i % 3);
          assert.equal(state['game.hidden'], i === 3 ? 0 : 1);
          assert.equal(state['game.phase'], i === 3 ? 2 : 1);
          if (i === 3) {
            assert.equal(state['game.gates'], 23);
            assert.equal(state['game.cleared'], 8);
          }
        }
        continue;
      }
      const frames = clean ? 900 : 330;
      const steps = recordSteps(inputs.slice(0, frames));
      await call('frame', { op: 'video', frames, steps, path: dir + (clean ? '/clean.mp4' : '/helmet.mp4') }, h.session);
      const state = await h.state();
      assert.equal(state['game.phase'], 1);
      assert.equal(state['game.cleared'], clean ? 3 : 1);
      if (clean) {
        assert.equal(state['game.hidden'], 1);
        await play(2, { l: true, south: true });
        assert.equal((await h.state())['game.hidden'], 1);
        await play(1, { south: true });
        assert.equal((await h.state())['game.hidden'], 0);
      }
      continue;
    }
    const replay = async (from, to, name) => {
      // Timelines start at the current frame, with an exclusive end.
      // Skipping one inserts a neutral input every time a replay is split.
      let frame = h.frame;
      const entries = [];
      for (const [run] of inputs.slice(from, to).matchAll(/(.)\1*/g)) {
        const buttons = ['south'];
        if (/[lL]/.test(run)) buttons.push('left');
        if (/[rR]/.test(run)) buttons.push('right');
        if (/[lr_]/.test(run)) buttons.push('west');
        entries.push({ frame, until: frame + run.length, buttons });
        frame += run.length;
      }
      await h.timeline(entries, frame);
      assert.equal(await shot(name), name.endsWith('finish') ? 2 : 1);
    };
    if (scenery) {
      await play(3, { l: true });
      await play(3);
      if (lower) {
        await play(3, { r: true });
        await play(3);
        let last = 0;
        for (const frame of [1025, 1170, 1305, 1316, 1321, 1326, 1340, 1392, 1522]) {
          await replay(last, frame, 'lower-' + (frame - 1));
          last = frame;
        }
        assert.equal((await h.state())['game.camera'], 1);
        continue;
      }
      let last = 0;
      for (const frame of [27, 73, 112, 153, 176, 226, 265, 334, 366, 481, 531, 706]) {
        await replay(last, frame, 'terrain-' + (frame - 1));
        last = frame;
      }
      const state = await h.state();
      assert.equal(state['game.hidden'], 1);
      assert.equal(state['game.cleared'], 2);
      continue;
    }
    if (practice) {
      // Dive off the cliff several gates in. Restore twice to catch stale
      // marker state, then finish using the original inputs from that tick.
      const originalBest = (await h.state())['game.cloudspireBest'];
      await replay(0, 520, 'practice-line');
      const before = await h.state();
      let tick;
      for (let attempt = 0; attempt < 2; attempt++) {
        await play(145, { south: true, left: true });
        const crash = await h.state();
        assert.equal(crash['game.phase'], 4);
        assert.ok(crash['game.checkpoint'] > 200);
        if (attempt) assert.equal(crash['game.checkpoint'], tick);
        tick = crash['game.checkpoint'];
        await play(70);
        await play(3, { west: true });
        await play(3);
        const restore = await h.state();
        assert.equal(restore['game.tick'], tick);
        assert.equal(restore['game.waiting'], 1);
        console.log('restored', tick, restore['game.x'], restore['game.gates']);
        if (!attempt) await play(1, { south: true });
      }
      await replay(tick, 520, 'practice-repeat');
      const after = await h.state();
      for (const key of ['tick', 'x', 'distance', 'speed', 'lean', 'gates', 'cleared'])
        assert.equal(after['game.' + key], before['game.' + key], key);
      await replay(520, inputs.length, 'practice-finish');
      const finish = await h.state();
      assert.equal(finish['game.practice'], 1);
      assert.equal(finish['game.tick'], inputs.length - 1);
      assert.equal(finish['game.gates'], 23);
      assert.equal(finish['game.cleared'], 8);
      assert.equal(finish['game.cloudspireBest'], originalBest);
      continue;
    }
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
    await replay(0, 185, 'whip');
    await replay(185, 189, 'gate');
    await replay(189, 362, 'descent');
    await replay(362, 507, 'orbit');
    await play(3, { east: true });
    await play(146, { south: true });
    await shot('hollow');
    await play(19, { south: true });
    await shot('approach');
    await play(12, { south: true });
    await shot('crest');
    await play(23, { south: true });
    assert.equal(await shot('washout'), 4);
    assert.equal((await h.state())['game.missed'], 1);
    await play(64);
    await shot('missed');
    const checkpoint = (await h.state())['game.checkpoint'];
    assert.ok(checkpoint > 0 && checkpoint < 130);
    await play(3, { west: true });
    await play(35);
    assert.equal(await shot('checkpoint'), 1);
    const paused = await h.state();
    assert.equal(paused['game.tick'], checkpoint);
    assert.equal(paused['game.practice'], 1);
    assert.equal(paused['game.waiting'], 1);
    await play(164 - checkpoint, { south: true });
    await play(3, { south: true, west: true });
    await play(50, { south: true });
    assert.equal(await shot('recovered'), 1);
    assert.equal((await h.state())['game.cleared'], 1);
    await play(3, { east: true });
    await play(3);
    await play(24, { south: true });
    assert.equal(await shot('chase'), 1);
    assert.equal((await h.state())['game.practice'], 0);
    assert.equal((await h.state())['game.checkpoint'], 0);
    await play(29, { south: true, west: true });
    await shot('jump');
    await play(59, { south: true });
    await shot('city');
    const shadow = trailLight(dir + '/city-' + gpu + '.png');
    const lit = trailLight(dir + '/crest-' + gpu + '.png');
    assert.ok(lit > shadow * 1.3, `Expected sunlight above the hollow, got ${lit} vs ${shadow}`);
    await play(60, { right: true });
    assert.equal(await shot('bank'), 1);
    assert.ok((await h.state())['game.bankHeight'] > .25);
    assert.ok((await h.state())['game.x'] > 0);
    await play(3, { east: true });
    await play(3);
    await play(3, { south: true });
    assert.equal((await h.state())['game.phase'], 1);
    await play(64, { left: true, south: true });
    assert.equal(await shot('edge'), 4);
    assert.ok((await h.state())['game.x'] < 0);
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
