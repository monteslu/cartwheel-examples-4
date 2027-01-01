import assert from 'node:assert/strict';
import { mkdirSync } from 'node:fs';
import { call, openCart, ROOT } from './lib/romdev.mjs';
import { readPng } from './lib/png.mjs';
import { runMovie } from './foreshore-trace.mjs';

const out = ROOT + '/out/gate/foreshore';
const hosts = process.argv.slice(2).filter((arg) => !arg.startsWith('--'));
const film = process.argv.includes('--film');
const early = process.argv.includes('--early');
const exposure = process.argv.includes('--exposure');
function roadLevel(file) {
  const { w, h, rgb } = readPng(file);
  assert.equal(w, 1920);
  assert.equal(h, 1080);
  // Clear pavement to the right of both boards. The nearest vehicle
  // changes during the first six frames of the countdown.
  let total = 0;
  for (let y = 798; y < 910; y++)
    for (let x = 1180; x < 1564; x++) {
      const i = 3 * (y * w + x);
      total += rgb[i] + rgb[i + 1] + rgb[i + 2];
    }
  return total / (3 * 112 * 384);
}
mkdirSync(out, { recursive: true });

for (const gpu of hosts.length ? hosts : ['gl', 'webgpu']) {
  const h = await openCart('foreshore', { gpu, seed: 12, tag: 'foreshore-drills' });
  const play = async (frames, buttons = {}) => {
    await call('input', { op: 'set', ports: [buttons] }, h.session);
    await h.step(frames);
  };
  const check = async (label, expected = {}, shot = false) => {
    const s = await h.state();
    console.log(
      gpu,
      label,
      ...[
        'guide',
        'review',
        'reviewTicks',
        'drill',
        'drillMark',
        'drillTicks',
        'drillPhase',
        'drillCountdown',
        'drillTries',
      ].map((k) => s['game.' + k]),
    );
    for (const [k, value] of Object.entries({ best: 0, wins: 0, trialCount: 0, trialBest: 0, ...expected }))
      assert.equal(s['game.' + k], value, label + ' ' + k);
    if (shot) await h.shot(out + '/' + label + '-' + gpu + '.png');
    return s;
  };
  const held = { south: true };
  const exit = { east: true };
  const down = { down: true };
  try {
    if (film || process.argv.includes('--tour')) {
      // A single controller stream. Fail the first pass, pause and
      // advance one frame, take a different line and try both drills.
      // --tour checks each handover. --film records it without cuts.
      const right = { south: true, right: true },
        left = { south: true, left: true };
      const steps = [
        [82],
        [1, held],
        [55, left],
        [320, held, { phase: 5, ticks: 295 }],
        [1, { west: true }],
        [54],
        [24, held, { reviewPaused: 1, reviewTicks: 54 }],
        [18, { right: true }, { reviewTicks: 55 }],
        [24],
        [1, down],
        [90, {}, { drill: 2, drillMark: 55, drillTicks: 55 }],
        [15, right],
        [273, held, { drill: 2, drillPhase: 1, drillTicks: 343 }],
        [1, exit],
        [34, {}, { review: 1, reviewTicks: 55 }],
        [1, exit],
        [31, {}, { review: 0, phase: 5, ticks: 295 }],
        [1, exit],
        [62, {}, { phase: 0 }],
        [1, down],
        [237, {}, { guide: 1, reviewTicks: 2233 }],
        [1, down],
        [90],
        [220, held, { drill: 4, drillPhase: 4 }],
        [1, down],
        [90],
        [60, left],
        [183, held, { drill: 3, drillTicks: 2229 }],
        [7],
        [1, held],
        [439, {}, { guide: 2, reviewTicks: 2716 }],
        [1, down],
        [90],
        [39, right],
        [569, held, { phase: 0, guide: 2, drill: 3, drillPhase: 2, drillTicks: 2709, practiceFinish: 219 }],
      ];
      if (film) {
        await runMovie(
          h,
          out + '/corner-drills-' + gpu + '.mp4',
          steps.map(([frames, buttons]) => ({ frames, ...buttons })),
          0,
        );
        await check('endOfTour', steps.at(-1)[2]);
      } else {
        for (const [i, [frames, buttons, expected]] of steps.entries()) {
          await play(frames, buttons);
          if (expected) await check('tour' + i, expected);
        }
      }
      continue;
    }
    await play(15);
    await check('chooseDrill', { phase: 0, drill: 0 }, true);
    await play(1, down);
    const first = { guide: 1, guideStart: 2055, reviewLength: 2233, phase: 0 };
    await play(77);
    await check('seePass', { ...first, review: 1, reviewTicks: 2132, drill: 0 }, true);
    await play(106);
    await check('seePassEnd', { ...first, reviewPaused: 1, reviewTicks: 2233 });
    {
      await play(1, { west: true });
      await check('nextGuide', { guide: 2, reviewTicks: 2320, reviewPaused: 0 });
      await play(1);
      await play(1, { west: true });
      await check('prevGuide', { ...first, review: 1, reviewTicks: 2055 });
      await play(1, { left: true });
      await check('guideFloor', { ...first, reviewTicks: 2055 });
    }
    await play(1, down);
    await play(2);
    await check('beforeAxles', { drillTicks: 1967 }, true);
    await play(8);
    await check('afterAxles', { drillTicks: 1975 }, true);
    const levels = ['beforeAxles', 'afterAxles'].map((name) =>
      roadLevel(out + '/' + name + '-' + gpu + '.png'),
    );
    console.log(gpu, 'road levels', ...levels);
    assert(Math.abs(levels[0] - levels[1]) < 14, 'Road illumination jumped during the approach');
    if (exposure) continue;
    await play(30);
    await check(
      'countIn',
      { ...first, review: 0, drill: 1, drillCountdown: 50, drillMark: 2055, drillTicks: 2005 },
      true,
    );
    await play(50);
    await check('go', { drill: 2, drillTicks: 2055, drillCountdown: 0 }, true);
    await play(76, held);
    await check('needLeft', { drill: 2, drillTicks: 2131 }, true);
    await play(66, held);
    await check('offLine', { ...first, drill: 4, drillTries: 1, drillPhase: 4 }, true);
    await play(1, down);
    await play(90);
    await check('tryTwo', { drill: 2, drillMark: 2055, drillTicks: 2055, drillTries: 2 });
    await play(60, { south: true, left: true });
    await play(57, held);
    await check('inside', { drill: 2, drillTicks: 2172, drillPhase: 1 }, true);
    await play(67, held);
    await check('cornerClear', { ...first, drill: 3, drillPhase: 1, drillTicks: 2229, drillTries: 2 }, true);
    await play(5);
    await play(1, held);
    const final = { guide: 2, guideStart: 2320, reviewLength: 2716, phase: 0 };
    await check('nextBend', { ...final, drill: 0, review: 1, reviewTicks: 2320 });
    await play(266);
    await check('seeFinish', { ...final, review: 1, reviewTicks: 2586 }, true);
    await play(135);
    await play(1, down);
    await play(90);
    await play(39, { south: true, right: true });
    await play(288, held);
    await check('oceanPass', { drill: 2, drillTicks: 2647, drillPhase: 1 }, true);
    await play(135, held);
    await check('firstInPractice', { ...final, drill: 3, drillPhase: 2, drillTicks: 2709 }, true);
    await check('practiceSalute', { practiceFinish: 73, finishTicks: 0 });
    await play(1, exit);
    await check('restoreFinal', { ...final, drill: 0, review: 1, reviewPaused: 1, reviewTicks: 2320 });
    {
      // The second lesson offers a deliberate handoff to an official
      // Open race. It must start at zero with the records untouched.
      await play(1, down);
      await play(90);
      await play(39, { south: true, right: true });
      await play(355, held);
      await play(2);
      await play(1, held);
      await check('drillHandoff', { mode: 0, phase: 1, ticks: 0, review: 0, drill: 0, guide: 0, points: 0 });
    }
    await play(2);
    await play(1, exit);
    await play(5);
    await check('drillTitle', { phase: 0, drill: 0, review: 0, guide: 0, mode: 0 });
    if (early) continue;

    // Miss the first car twice. The third line clears the car and
    // stays live, while the saved result remains the original crash.
    await play(1, held);
    await play(55, { south: true, left: true });
    await play(244, held);
    const original = { phase: 5, ticks: 295, reviewLength: 295 };
    const crash = await check('lastSeconds', { ...original, drill: 0, review: 0 }, true);
    await play(1, down);
    await play(90);
    await check('beforeImpact', { ...original, drill: 2, drillMark: 55, drillTicks: 55 });
    await play(247, held);
    await check(
      'sameImpact',
      {
        ...original,
        drill: 4,
        drillPhase: 5,
        drillTicks: 295,
        drillX: crash['game.x'],
        drillDistance: crash['game.distance'],
      },
      true,
    );
    await play(1, down);
    await play(90);
    await play(15, { south: true, right: true });
    await play(229, held);
    await check('escape', { ...original, drill: 2, drillPhase: 1, drillTries: 2, drillTicks: 299 }, true);
    await play(6, held);
    await play(1, exit);
    await check('holdFrame', { ...original, drill: 0, review: 1, reviewPaused: 1, reviewTicks: 55 }, true);
    await play(2);
    await play(1, { right: true });
    await check('oneLater', { ...original, reviewTicks: 56 });
    await play(1, down);
    await play(90);
    await check('startExact', { ...original, drill: 2, drillMark: 56, drillTicks: 56 });
    await play(16, { south: true, north: true });
    await play(12, held);
    await check('tryCamera', { drill: 2, drillTicks: 84, camera: 1, transition: 0, reviewCamera: 3 });
    await play(2, { start: true });
    const stopped = await check('frozenDrill', { drill: 2 });
    // South selects Resume in the shell. Steering alone must not move
    // the practice rider until Start closes the pause screen.
    await play(18, { right: true });
    await check('sameDrill', {
      drill: 2,
      drillTicks: stopped['game.drillTicks'],
      drillX: stopped['game.drillX'],
    });
    await play(2, { start: true });
    await play(6, held);
    await play(1, down);
    await check('earlyRestart', { drill: 1, drillCountdown: 90, drillMark: 56, drillTries: 2 });
    await play(90);
    await play(250, held);
    await check('lateCrash', { ...original, drill: 4, drillPhase: 5 });
    await play(1, { left: true });
    await check('moveEarlier', { drill: 1, drillMark: 0, drillTicks: 0, drillTries: 3 });
    await play(90);
    await check('fromLaunch', { drill: 2, drillTicks: 0 });
    await play(1, exit);
    await play(1);
    await play(1, held);
    await play(308);
    await check('originalCrash', {
      ...original,
      review: 1,
      reviewTicks: 295,
      reviewPhase: 5,
      reviewPaused: 1,
      reviewX: crash['game.x'],
      reviewDistance: crash['game.distance'],
    });
    await play(1, exit);
    await play(1, held);
    await check('officialRestart', { drill: 0, phase: 1, ticks: 0, review: 0, points: 0 });
  } finally {
    await h.close();
  }
}
