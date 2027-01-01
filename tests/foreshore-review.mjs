import { mkdirSync } from 'node:fs';
import assert from 'node:assert/strict';
import { call, openCart, ROOT } from './lib/romdev.mjs';
import { controls, rideTo, runMovie } from './foreshore-trace.mjs';

const dir = ROOT + '/out/gate/foreshore';
mkdirSync(dir, { recursive: true });
const gallery = process.argv.includes('--gallery');
const finishOnly = process.argv.includes('--finish');
const film = process.argv.includes('--film');
const hosts = process.argv.slice(2).filter((arg) => !arg.startsWith('--'));

// From the timing beam, run a single continuous capture. Hold the
// half-speed slide, step the planted hand both ways, then play through
// the line and return to the moving result without a cut or a reset.
function filmInputs() {
  const moves = [{ frames: 130 }, { frames: 1, west: true }];
  let tick = 0;
  const to = (end, buttons = {}, rate = 1) => {
    assert(end > tick);
    moves.push({ frames: (end - tick) * rate, ...buttons });
    tick = end;
  };
  to(138);
  to(252, { north: true });
  to(268);
  to(292, { north: true, west: true }, 2);
  to(315, {}, 2);
  to(321, { west: true }, 4);
  to(326, {}, 4);
  to(372, { west: true, north: true });
  to(431);
  to(456, { north: true });
  to(463);
  to(480, { west: true }, 2);
  moves.push(
    { frames: 8, south: true },
    { frames: 6, left: true },
    { frames: 8, right: true },
    { frames: 8 },
    { frames: 1, south: true },
  );
  to(509, {}, 2);
  to(514, { west: true }, 4);
  to(518, {}, 4);
  to(639, { west: true, up: true });
  to(670);
  to(776, { north: true });
  to(827);
  to(964, { north: true });
  to(1036);
  to(1215, { north: true });
  to(1270);
  to(1407, { north: true });
  to(1453);
  to(1602, { north: true });
  to(1698);
  to(1814, { north: true });
  to(1852);
  to(2025, { north: true });
  to(2129);
  to(2275, { north: true });
  to(2304);
  to(2388, { north: true });
  to(2404);
  to(2464, { north: true });
  to(2478);
  to(2548, { north: true });
  to(2556);
  to(2661, { north: true });
  to(2684, { up: true });
  to(2714);
  moves.push({ frames: 41 }, { frames: 1, east: true }, { frames: 248 });
  return moves;
}

for (const gpu of hosts.length ? hosts : ['gl', 'webgpu']) {
  const h = await openCart('foreshore', { gpu, seed: 12, tag: 'foreshore-review' });
  const play = async (frames, buttons = {}) => {
    if (!frames) return;
    await call('input', { op: 'set', ports: [buttons] }, h.session);
    await h.step(frames);
  };
  let gap = 0;
  const check = async (name, expect = {}, shot = false) => {
    const s = await h.state();
    for (const [key, value] of Object.entries(expect))
      assert.equal(s['game.' + key], value, name + ' ' + key);
    gap = Math.max(gap, Math.abs(s['game.wheelGap']));
    assert(gap < 0.001, name + ' wheel gap ' + gap);
    if (shot) await h.shot(dir + '/' + name + '-' + gpu + '.png');
    console.log(
      gpu,
      name,
      s['game.phase'],
      s['game.ticks'],
      s['game.reviewTicks'],
      s['game.reviewPhase'],
      s['game.reviewCamera'],
    );
    return s;
  };
  try {
    await play(14);
    await play(1, { south: true });
    const samples = new Map();
    let tick = 0;
    const raceTicks = 2714;
    const route = gallery
      ? [
          21, 87, 211, 287, 293, 296, 303, 338, 480, 598, 820, 1072, 1854, 2426, 2514, 2602, 2695, 2705, 2707,
          2710,
        ]
      : [286, 480, 820, 1072, 2514, 2602];
    for (const target of [...route, raceTicks]) {
      tick = await rideTo(h, controls, tick, target);
      const s = await check('live' + tick, { ticks: target }, finishOnly && target >= 2300);
      samples.set(
        tick,
        Object.fromEntries(
          ['x', 'distance', 'points', 'phase'].map((k) => [
            'review' + k[0].toUpperCase() + k.slice(1),
            s['game.' + k],
          ]),
        ),
      );
    }
    const saved = { ticks: raceTicks, phase: 2, points: 4850, best: raceTicks, camera: 0 };
    await check('beam', { ...saved, review: 0, finishTicks: 0 }, true);
    if (film) {
      const moves = filmInputs();
      await runMovie(h, dir + '/instant-replay-' + gpu + '.mp4', moves, 0);
      await check('endMovie', {
        ...saved,
        review: 0,
        reviewCamera: 3,
        reviewTicks: raceTicks,
        reviewPhase: 2,
        finishTicks: 378,
      });
      continue;
    }
    let now = 0;
    for (const after of gallery || finishOnly ? [16, 42, 84, 142, 240, 435, 784] : [84, 240, 435]) {
      await play(after - now);
      now = after;
      await check('salute' + after, { ...saved, finishTicks: after }, true);
    }
    if (finishOnly) continue;
    await play(1, { west: true });
    await check(
      'reviewStart',
      { ...saved, review: 1, reviewTicks: 0, reviewPaused: 0, reviewCamera: 3, reviewRate: 1 },
      true,
    );
    tick = 0;
    for (const target of [...route, raceTicks]) {
      // Capture the duel using the same hide command available to a
      // player. Restore the timeline before the next measured point.
      if (target === 1072) {
        await play(1, { up: true });
        tick++;
      }
      await play(target - tick);
      tick = target;
      await check(
        'rail' + tick,
        {
          ...saved,
          review: 1,
          reviewTicks: tick,
          reviewPaused: Number(tick === raceTicks),
          reviewHidden: Number(tick === 1072),
          ...samples.get(tick),
        },
        true,
      );
      if (target === 1072) {
        await play(1, { up: true });
        tick++;
      }
    }
    await play(1, { left: true });
    await check('freeze', { ...saved, reviewPaused: 1, reviewTicks: 2713, reviewPhase: 1 });
    await play(6);
    await play(1, { right: true });
    await check('frame', { ...saved, reviewPaused: 1, reviewTicks: 2714, reviewPhase: 2 });
    await play(1, { south: true });
    await check('again', { ...saved, reviewPaused: 0, reviewTicks: 0 });
    await play(5, { west: true });
    await check('half', { ...saved, reviewRate: 2, reviewTicks: 2 });
    await play(1);
    await play(15, { west: true });
    await check('quarter', { ...saved, reviewRate: 4, reviewTicks: 6 });
    await play(1, { right: true });
    await check('ahead', { ...saved, reviewTicks: 186 });
    await play(1, { left: true });
    await check('behind', { ...saved, reviewTicks: 6 });
    await play(1, { west: true, north: true });
    await check('full', { ...saved, reviewRate: 1, reviewCamera: 0, reviewTicks: 7 });
    await play(1, { up: true });
    await play(1, { north: true });
    await play(1, { south: true });
    await check(
      'unframed',
      { ...saved, reviewTicks: 9, reviewPaused: 1, reviewCamera: 1, reviewHidden: 1 },
      true,
    );
    await play(20);
    await play(1, { up: true, north: true });
    await check('aerial', { ...saved, reviewTicks: 9, reviewPaused: 1, reviewCamera: 2, reviewHidden: 0 });
    await play(1, { east: true });
    const original = await check('restored', { ...saved, review: 0, finishTicks: now });
    const complete = { ...saved, wins: original['game.wins'], finishTicks: now };
    await play(1, { down: true });
    await play(90);
    await check('forkVictory', { ...complete, drill: 2, drillMark: 2474, drillTicks: 2474 });
    await rideTo(h, controls, 2474, raceTicks);
    await play(97);
    await check('secondVictory', {
      ...complete,
      drill: 3,
      drillPhase: 2,
      drillTicks: 2714,
      drillPoints: 4850,
      practiceFinish: 97,
    });
    await play(1, { east: true });
    await play(1);
    await check('returnVictory', { ...complete, drill: 0, review: 1, reviewPaused: 1, reviewTicks: 2474 });
    await play(1, { east: true });
    await check('sameVictory', { ...complete, drill: 0, review: 0 });
    // A failed run replaces the review, while the best time persists.
    await play(1, { south: true });
    await play(55, { south: true, left: true });
    await play(290, { south: true });
    const crash = await check('crash', { phase: 5, best: raceTicks, review: 0 });
    await play(1, { west: true });
    await play(348);
    await check(
      'lastPass',
      {
        phase: 5,
        reviewPhase: 5,
        review: 1,
        reviewPaused: 1,
        reviewTicks: crash['game.ticks'],
        reviewDistance: crash['game.distance'],
        reviewX: crash['game.x'],
        reviewPoints: crash['game.points'],
      },
      true,
    );
    await play(1, { east: true });
    await play(1, { south: true });
    await check('retry', { phase: 1, ticks: 0, review: 0, best: raceTicks, points: 0 });
  } finally {
    console.log(gpu, 'largest wheel gap since launch', gap);
    await h.close();
  }
}
