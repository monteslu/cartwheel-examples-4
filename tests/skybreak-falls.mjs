// Leave the exposed edge, miss the jump and overshoot the lower turn.
// Use the live controls on every mountain, including mirrored banks.
import assert from 'node:assert/strict';
import { mkdirSync } from 'node:fs';
import { join } from 'node:path';
import { call, openCart, ROOT } from './lib/romdev.mjs';
import { checkWorld } from './lib/skybreak-frame.mjs';
const dir = join(ROOT, 'out/gate/skybreak');
mkdirSync(dir, { recursive: true });
const gpu = process.argv[2] || 'gl';
const flag = k => process.argv.includes('--' + k);
const times = [
  [50, 46, 46, 50, 50, 46, 47],
  [187, 184, 180, 190, 180, 182, 188],
  [244, 243, 240, 247, 243, 239, 249],
];
const south = { south: true };
const h = await openCart('skybreak', { gpu, seed: 42, tag: 'skybreak-falls' });
// Submit the controls, snapshots and state checks as one schedule per fall.
function schedule() {
  const steps = [],
    looks = [],
    checks = [];
  let at = 0;
  function play(frames, buttons = {}) {
    steps.push({ frames, input: { ports: [buttons] } });
    at += frames;
  }
  function tap(key) {
    play(3, { [key]: true });
    play(3);
  }
  function expect(fields = {}, name = '') {
    const shot = name ? join(dir, 'drop-' + name + '-' + gpu + '.png') : undefined;
    looks.push({ frame: at, shot, fields: Object.keys(fields).map(key => 'game.' + key) });
    checks.push(fields);
  }
  async function run(video) {
    if (video) {
      await call(
        'frame',
        { op: 'video', frames: at, steps, path: join(dir, 'drop-' + video + '-' + gpu + '.mp4') },
        h.session,
      );
      return;
    }
    const reply = await call('input', { op: 'sequence', steps, looks }, h.session);
    assert.equal(reply.framesRun, at);
    assert.equal(reply.lookResults.length, looks.length);
    for (const [i, { frame, fields }] of reply.lookResults.entries()) {
      assert.equal(frame, looks[i].frame);
      for (const [key, value] of Object.entries(checks[i]))
        assert.equal(fields['game.' + key], value, key + ' at frame ' + frame);
      if (looks[i].shot) checkWorld(looks[i].shot);
    }
  }
  return { play, tap, expect, run };
}
async function fall(k, j, first) {
  const { play, tap, expect, run } = schedule();
  if (first) {
    play(15);
    tap('south');
  }
  if (k && !j) tap(flag('quick') ? 'left' : 'right');
  if (j === 2) tap('up');
  const steer = { south: true, [k === 1 || k === 5 ? 'right' : 'left']: true };
  const end = times[j][k];
  const key = k + '-' + j;
  play(1, south);
  if (j === 2) play(220, south);
  play(end - (j === 2 ? 220 : 0), j === 1 ? south : steer);
  const fallen = { route: k, tick: end, phase: 4, missed: Number(j === 1) };
  expect({ ...fallen, fallTicks: 0 });
  let before = 0;
  for (const t of flag('motion') ? [2, 12, 24, 39, 59, 72] : [72]) {
    play(t - before);
    expect({ ...fallen, fallTicks: t }, key + '-' + t);
    before = t;
  }
  if (flag('views')) {
    for (let i = 1; i <= 3; i++) {
      tap('r');
      expect({ finishShot: i % 3, camera: 0 }, i === 3 ? '' : key + '-angle' + i);
    }
  }
  if (k === 0 && j === 1) {
    tap('l');
    expect({ finishHidden: 1 }, 'clean');
    tap('l');
    expect({ finishHidden: 0 });
    play(24, { l: true });
    expect({ replay: 1 });
    tap('east');
    expect({ ...fallen, fallTicks: 72, replay: 0 });
  }
  tap('down');
  expect({ waiting: 1, practice: 1, phase: 1, reviewing: 0 }, k === 0 && j === 1 ? 'resume' : '');
  play(33, south);
  expect({ waiting: 0, practice: 1, phase: 1 });
  tap('east');
  if (j === 2) tap('down');
  expect({ phase: 0, mode: 0, practice: 0 });
  await run();
  console.log('Passed', key, end);
}

// Ride the second attempt from the selected history frame. No
// teleporting the bike, debug commands or resumed video state.
async function secondChance() {
  const setup = schedule();
  setup.play(15);
  setup.tap('south');
  setup.expect({ phase: 0, route: 0 });
  await setup.run();
  const { play, expect, tap, run } = schedule();
  play(188, south);
  expect({ tick: 187, phase: 4, missed: 1, approach: 101 });
  play(26);
  expect({ fallTicks: 26 }, 'plunge');
  play(78);
  expect({ finishShot: 0, phase: 4 }, 'miss');
  play(43);
  tap('down');
  play(43);
  expect({ phase: 1, tick: 101, practice: 1, waiting: 1, reviewing: 0 }, 'ready');
  play(26, south);
  play(11, { ...south, left: true });
  play(27, south);
  expect({ tick: 164, phase: 1, practice: 1 }, 'lip');
  play(2, { ...south, west: true });
  play(5, south);
  play(17, { ...south, west: true, up: true });
  expect({ tick: 188, phase: 1, practice: 1 }, 'trick');
  play(10, { ...south, down: true });
  play(18, south);
  expect({ tick: 216, phase: 1, practice: 1, cleared: 1, flips: 1, gates: 1, pumped: 38 }, 'landing');
  play(64, south);
  expect({ tick: 280, phase: 1, practice: 1, cleared: 1 });
  await run(flag('clip') ? 'retry' : undefined);
  const state = await h.state();
  assert.equal(state['game.tick'], 280);
  assert.equal(state['game.practice'], 1);
  assert.equal(state['game.flips'], 1);
  assert.equal(state['game.cleared'], 1);
  console.log('Recovered and cleared the jump with a backflip');
}
try {
  if (flag('retry') || flag('clip')) await secondChance();
  else
    for (let k = 0; k < 7; k++) {
      if (flag('quick') && k > 0 && k < 6) continue;
      for (let j = 0; j < 3; j++) await fall(k, j, k === 0 && j === 0);
    }
} finally {
  await h.close();
}
