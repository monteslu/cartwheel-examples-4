// Enter the Cup from the same title screen as the player. The opening
// lets us see every rival up close in a slipstream and at the first lip.
import assert from 'node:assert/strict';
import { checkCrownline, checkFlight, checkWorld } from './lib/skybreak-frame.mjs';
import { mkdirSync, readFileSync } from 'node:fs';
import { ROOT, call, openCart } from './lib/romdev.mjs';

const flag = key => process.argv.includes('--' + key);
const gpu = process.argv[2] || 'gl';
const full = flag('full');
const valley = flag('valley');
const river = flag('river');
const survey = flag('survey');
const line = flag('line') || survey;
const route = flag('crown') || full || valley || river || survey ? 6 : 0;
const lens = flag('chase') || valley ? 2 : flag('shoulder') ? 1 : 0;
const dir = ROOT + '/out/gate/skybreak';
mkdirSync(dir, { recursive: true });
const file = (line ? 'field-' : 'cup-') + route + '-' + ['helmet', 'shoulder', 'chase'][lens];
const race = '.' + readFileSync(ROOT + '/tests/skybreak-cup.inputs', 'utf8').trim().split(/\s+/)[route];
const steps = line => Array.from(line.matchAll(/(.)\1*/g), ([run]) => ({
  frames: run.length,
  input: { ports: [{ south: true, left: /[Ll]/.test(run), right: /[Rr]/.test(run), down: /[lr_]/.test(run) }] },
}));
const h = await openCart('skybreak', { gpu, seed: 42, tag: 'skybreak-cup' });
const play = async (n, buttons = {}) => {
  await call('input', { op: 'set', ports: [buttons] }, h.session);
  await h.step(n);
};
const tap = async input => {
  await play(3, input);
  await play(3);
};
const shot = async name => {
  const path = dir + '/' + file + '-' + name + '-' + gpu + '.png';
  await h.shot(path);
  checkWorld(path);
  if (line && route === 6 && lens === 0 && name === 158 && flag('clean')) checkFlight(path);
  if (line && route === 6 && lens === 0 && name === 187 && flag('clean')) checkCrownline(path);
  const state = await h.state();
  console.log(name, ...['phase', 'tick', 'route', 'mode', 'place', 'passes', 'wake', 'draft', 'distance', 'teal', 'gold', 'cupRounds', 'cupBest', 'cupPoints']
    .map(key => state['game.' + key]));
  return state;
};
async function recordCup() {
  assert.equal(lens, 0);
  const reel = race + '.'.repeat(116);
  const cuts = [0, 358, 745, 1155, 1532, 2092, 2540, 3060, 3525, reel.length];
  const hud = [false, true, false, false, true, true, false, false, true];
  for (let i = 0; i < cuts.length - 1; i++) {
    const source = reel.slice(cuts[i], cuts[i + 1]);
    const start = steps(source.slice(0, 3));
    if (i) for (const step of start) {
      step.input.ports[0].r = true;
      step.input.ports[0].l = hud[i - 1] !== hud[i];
    }
    await call('frame', { op: 'video', frames: source.length,
      steps: [...start, ...steps(source.slice(3))],
      path: dir + '/cup-run-' + gpu + '-' + i + '.mp4' }, h.session);
    const state = await shot('stage-' + i);
    assert.equal(state['game.cup'], 1);
    assert.equal(state['game.camera'], i % 3);
    assert.equal(state['game.hidden'], hud[i] ? 0 : 1);
    if (i < cuts.length - 2) {
      assert.equal(state['game.phase'], 1);
      assert.equal(state['game.tick'], cuts[i + 1] - 1);
    } else {
      assert.equal(state['game.phase'], 2);
      assert.equal(state['game.tick'], race.length - 1);
      assert.equal(state['game.cupPoints'], 10);
      assert.equal(state['game.gates'], 31);
      assert.equal(state['game.cleared'], 14);
    }
  }
}
async function skip(source, from = h.frame) {
  if (!source.length) return;
  let next = from;
  const entries = steps(source).map(({ frames, input }) => {
    const frame = next;
    next += frames;
    const buttons = Object.keys(input.ports[0]).filter(k => input.ports[0][k]);
    return { frame, until: next, buttons };
  });
  await h.timeline(entries, next);
}

// An uninterrupted input tape. Ride through the high park, the long
// chute, the last switchback and the jump into the finish meadow.
async function valleyPasses() {
  // Direct video calls advance the host outside the step counter.
  const base = h.frame;
  const runs = [[0, 342], [1501, 1813], [3306, 3684], [3865, 4124]];
  let at = 0;
  for (const [i, [start, end]] of runs.entries()) {
    await skip(race.slice(at, start), base + at);
    const cue = steps(race.slice(start, start + 3));
    if (i) for (const step of cue) step.input.ports[0].r = true;
    await call('frame', { op: 'video', frames: end - start,
      steps: [...cue, ...steps(race.slice(start + 3, end))],
      path: dir + '/valley-' + gpu + '-' + i + '.mp4' }, h.session);
    const state = await shot('pass-' + i);
    assert.equal(state['game.tick'], end - 1);
    assert.equal(state['game.phase'], 1);
    assert.equal(state['game.camera'], (i + 2) % 3);
    assert.equal(state['game.hidden'], 1);
    assert.equal(state['game.cup'], 1);
    at = end;
  }
}
// One continuous take from the handlebars. Use the same steering tape
// for the stills, the sound recording and the full Cup finish.
async function recordRiver() {
  const frames = 863;
  assert.equal(lens, 0);
  await call('frame', {
    op: 'video', frames, steps: steps(race.slice(0, frames)),
    path: dir + '/river-' + gpu + '.mp4',
  }, h.session);
  const state = await shot('river');
  assert.equal(state['game.phase'], 1);
  assert.equal(state['game.tick'], frames - 1);
  assert.equal(state['game.cup'], 1);
  assert.equal(state['game.hidden'], 1);
  assert.equal(state['game.camera'], 0);
  assert.ok(state['game.cleared'] >= 3 && state['game.gates'] >= 5);
}

async function main() {
  await play(15);
  await tap({ south: true });
  if (route === 6) await tap({ left: true });
  await tap({ down: true });
  await tap({ down: true });
  for (let i = 0; i < lens; i++) await tap({ r: true });
  if (flag('clean') || full || valley || river) await tap({ l: true });
  const menu = await shot('menu');
  assert.equal(menu['game.cup'], 1);
  assert.equal(menu['game.route'], route);
  assert.equal(menu['game.mode'], 3);
  assert.equal(menu['game.camera'], lens);
  if (full) return recordCup();
  if (valley) return valleyPasses();
  if (river) return recordRiver();
  const beats = survey ?
    [74, 215, 518, 1165, 1620, 1973, 1990, 2000, 2004, 2010, 2016, 2020, 2045, 2430, 2800, 3370, 3524, 3569, 3745, 3990, 4100, 4121] :
    line ?
    [28, 45, 57, 65, 74, 84, 99, 110, 122, 129, 146, 153, 158, 164, 174, 187, 203, 239, 294, 353, 556] :
    [0, 15, 32, 53, 74, 91, 108, 137, 151, 165, 183, 197, 213, 234, 255];
  let at = -1;
  for (const tick of beats) {
    if (line) {
      await skip(race.slice(at + 1, tick + 1));
    } else {
      await play(tick - at, { south: true, down: !flag('coast') });
    }
    const state = await shot(tick);
    assert.equal(state['game.tick'], tick);
    assert.equal(state['game.phase'], 1);
    assert.equal(state['game.cup'], 1);
    assert.equal(state['game.ghostActive'], 0);
    if (line && route === 6 && tick === 158)
      assert.ok(Math.abs(state['game.redFlip'] - .5) < .01, 'Red should be inverted above the lip');
    if (line && route === 6 && (tick === 129 || tick === 174)) assert.equal(state['game.redFlip'], 0);
    at = tick;
  }
}

try {
  await main();
} finally {
  await h.close();
}
