// Race red to the flags above the ford. Use a copy to exercise a
// complete save/reload cycle without opening the rider's own times.
import assert from 'node:assert/strict';
import { copyFileSync, constants, mkdirSync, mkdtempSync, rmSync } from 'node:fs';
import { join } from 'node:path';
import { tmpdir } from 'node:os';
import { call, cartPath, openCart, ROOT } from './lib/romdev.mjs';
import { checkWorld } from './lib/skybreak-frame.mjs';
import { readPng } from './lib/png.mjs';

const gpu = process.argv[2] || 'webgpu';
const want = k => process.argv.includes('--' + k);
const wire = want('wire');
const rain = want('rain');
const photos = want('photos');
assert.ok(!(wire && rain));
const camera = want('shoulder') ? 1 : want('chase') ? 2 : 0;
const tour = want('tour') || want('film');
const midday = (tour && !rain) || want('midday'),
  full = want('full'),
  film = want('film');
const tag = rain ? 'skybreak-after-rain' : wire ? 'skybreak-high-wire' : 'skybreak-river-run';
const dir = join(ROOT, 'out', tag);
mkdirSync(dir, { recursive: true });
if (tour) assert.equal(camera, 0);
const name = tour ? 'tour' : (midday ? 'day-' : 'late-') + ['helmet', 'shoulder', 'chase'][camera];
const source = cartPath('skybreak'),
  scratch = mkdtempSync(join(tmpdir(), tag + '-'));
process.env.GROUNDSWELL_CART_DIR = scratch;
let cart;
async function play(frames, pad = {}) {
  await call('input', { op: 'set', ports: [pad] }, cart.session);
  await cart.step(frames);
}
async function tap(b) {
  await play(3, { [b]: true });
  await play(3);
}
async function read() {
  return Object.fromEntries(
    Object.entries(await cart.state())
      .filter(([k]) => k.startsWith('game.'))
      .map(([k, v]) => [k.slice(5), v]),
  );
}
async function snap(label, expect = {}, capture = true) {
  const s = await read();
  console.log(
    label,
    rain ? s.afterRain : wire ? s.highWire : s.river,
    s.phase,
    s.route,
    s.tick,
    s.distance.toFixed(2),
    s.riverGap.toFixed(3),
    s.riverPasses,
    s.riverTime,
    s.riverBest,
    s.camera,
    s.direct,
    s.replay,
    s.trailPumps,
  );
  for (const [k, v] of Object.entries(expect)) assert.equal(s[k], v, label + ' ' + k);
  if (capture) {
    const file = join(dir, name + '-' + label + '-' + gpu + '.png');
    await cart.shot(file);
    if (s.phase === 1 && !s.replay) {
      checkWorld(file);
      const { rgb } = readPng(file);
      let black = 0;
      for (let i = 0; i < rgb.length; i += 3) if (!(rgb[i] | rgb[i + 1] | rgb[i + 2])) ++black;
      assert.equal(black, 0, 'Unexposed pixels in ' + file);
    }
  }
  return s;
}
const pedal = { south: true };
const tuck = { south: true, down: true };
async function launch(cold = false) {
  cart = await openCart('skybreak', { gpu, seed: null, tag });
  await play(16);
  if (!cold) await snap('title');
  await tap('down');
  if (!cold) await snap('menu');
  await tap('south');
  if (rain) await tap('up');
  if (wire) {
    await snap('river', { phase: 0, river: 1, highWire: 0 }, false);
    await tap('west');
  }
  const start = await snap(cold ? 'restored' : 'intro', {
    river: 1,
    highWire: +wire,
    afterRain: +rain,
    mode: 5,
    route: 6,
    tick: 0,
    phase: 0,
    direct: 0,
  });
  assert.ok(start.memoryPages < 16384);
  if (cold) return start;
  if (!!start.sunset === midday) await tap('right');
  for (let n = (camera + 3 - start.camera) % 3; n > 0; --n) await tap('r');
  await snap('start', { river: 1, riverBest: 0, sunset: +!midday, camera });
}
try {
  copyFileSync(source, join(scratch, 'skybreak.wasc'), constants.COPYFILE_FICLONE);
  await launch();
  const steps = [];
  // Keep the pre-race weather and wind in a recording without
  // advancing the competition clock or moving any control inputs.
  const leadIn = want('grid') ? 96 : 0;
  const before = leadIn && film ? leadIn + 1 : 0;
  if (before) {
    steps.push({ frames: leadIn, input: { ports: [{}] } });
    steps.push({ frames: 1, input: { ports: [pedal] } });
  } else {
    if (leadIn) {
      const { gridTicks } = await read();
      await play(leadIn);
      await snap('hold', { phase: 0, tick: 0, gridTicks: gridTicks + leadIn });
    }
    await play(1, pedal);
  }
  let tick = 0;
  async function go(until, keys = tuck, label) {
    const n = until - tick;
    tick = until;
    assert.ok(n > 0);
    if (film) steps.push({ frames: n, input: { ports: [keys] } });
    else {
      await play(n, keys);
      if (label && !photos) await snap(label);
    }
  }
  async function checkPhoto(result) {
    let angle = result.finishShot;
    while (angle !== 3) {
      await tap('r');
      const shot = (await read()).finishShot;
      assert.equal(shot, angle === 0 ? 3 : (angle + 1) % 3);
      angle = shot;
    }
    const steady = {
      phase: result.phase,
      tick: result.tick,
      riverTime: result.riverTime,
      riverGap: result.riverGap,
      riverBest: result.riverBest,
    };
    await snap('timing', { ...steady, finishShot: 3, photoZoom: 0 });
    await play(64, { right: true });
    await snap('right', { ...steady, finishShot: 3 });
    await play(43, { left: true });
    await tap('l');
    await play(45, { up: true });
    await snap('tight', { ...steady, finishShot: 3, finishHidden: 1, photoZoom: 1 });
    await play(45, { left: true, down: true });
    await snap('overhead', { ...steady, finishShot: 3, photoZoom: 0 });
    await tap('l');
    for (const shot of [1, 2, 0]) {
      await tap('r');
      await snap('angle' + shot, { ...steady, finishShot: shot, finishHidden: 0 });
    }
  }
  if (rain) {
    // A short pull to the left lets us pass on the first pitch.
    // Release the stick and watch Red reclaim the lead on the rise.
    const loss = want('loss');
    await go(32, tuck, 'wake');
    await go(64, tuck, 'spray');
    await go(114, tuck, 'launch');
    if (tour) await go(117, { ...tuck, l: true });
    await go(181, tuck, 'dive');
    await go(234, tuck, 'drop');
    await go(395, tuck, 'close');
    await go(410, loss ? tuck : { ...tuck, left: true }, 'left');
    if (tour) await go(413, { ...tuck, r: true });
    await go(475, tuck, 'pair');
    await go(500, tuck, 'pass');
    await go(674, tuck, 'chute');
    await go(761, tuck, 'rut');
    if (tour) await go(764, { ...tuck, r: true });
    await go(821, tuck, 'wash');
    await go(900, tuck, 'level');
    await go(962, tuck, 'ridge');
    await go(1070, tuck, 'landing');
    if (tour) {
      await go(1156);
      await go(1159, { ...tuck, r: true });
      await go(1162, { ...tuck, l: true });
    }
    await go(1220, tuck, 'split');
    await go(1415, tuck, 'turn');
    await go(1485, tuck, 'line');
    await go(1530, tuck, 'photo');
    if (tour) {
      await go(1578, {});
      await go(1600, { l: true });
      await go(1604, {});
      await go(1608, { l: true });
      await go(1622, { down: true });
      await go(1631, { left: true });
      await go(1684, {}, 'replay');
      await go(1778, {}, 'duel');
      await go(1864, {}, 'sprint');
      await go(1865, { south: true });
      await go(1891, {}, 'winner');
      await go(1894, { r: true });
      await go(1950, {}, 'timing');
      await go(1990, { right: true }, 'timing-side');
      await go(1993, { l: true });
      await go(1997, {});
      await go(2011, { up: true });
      await go(2078, { left: true }, 'timing-top');
      await go(2095, { down: true, left: true });
      await go(2101, {});
      await go(2104, { l: true });
      await go(2128, {}, 'margin');
      await go(2131, { r: true });
      await go(2154, {}, 'front');
      await go(2157, { r: true });
      await go(2228, {}, 'finish');
    } else await go(1634, {});
    if (film)
      await call(
        'frame',
        { op: 'video', steps, frames: tick + before, path: join(dir, name + '-' + gpu + '.mp4') },
        cart.session,
      );
    const result = await snap('result', {
      river: 1,
      highWire: 0,
      afterRain: 1,
      phase: loss ? 3 : 2,
      riverPasses: loss ? 0 : 3,
      newBest: +!loss,
    });
    if (loss) assert.ok(result.riverGap < 0 && !result.riverBest);
    else {
      assert.equal(result.riverBest, result.riverTime);
      assert.ok(result.riverGap > 0 && result.riverGap < 0.25);
    }
    if ((photos || full) && !loss && Math.abs(result.riverGap) <= 2.25) await checkPhoto(result);
    if (full && !loss) {
      const best = result.riverBest;
      await tap('west');
      await snap('river', { phase: 0, river: 1, highWire: 0, afterRain: 0, riverBest: 0 }, false);
      await tap('west');
      await snap('wire', { phase: 0, river: 1, highWire: 1, afterRain: 0, riverBest: 0 }, false);
      await tap('west');
      await snap(
        'again',
        { phase: 0, afterRain: 1, riverBest: best, grime: 0, redGrime: 0, visor: 0 },
        false,
      );
      await play(1, { south: true });
      await play(64, tuck);
      const live = await snap('loaded', { phase: 1, tick: 64, practice: 0 });
      const { tick, distance, velocity, grime, redGrime, visor } = live;
      assert.ok(grime > 0 && redGrime > 0);
      if (!live.camera) assert.ok(visor > 0);
      const match = { tick, distance, velocity, grime, redGrime };
      // A replay is a view through an external camera. The splatter on the
      // kit travels with the rider. Droplets on the goggles stay in Helmet.
      await play(46, tuck);
      await play(22, { ...tuck, l: true });
      await play(1);
      const hold = await snap('hold', { phase: 1, replay: 1, practice: 0, visor: 0 }, false);
      const back = hold.tick - tick - 1;
      await play(1 + Math.floor(back / 3), { north: true });
      for (let i = 0; i < back % 3; ++i) {
        await play(1);
        await play(1, { north: true });
      }
      await snap('scrub', { ...match, replay: 1, practice: 0, visor: 0 });
      await play(1, { south: true });
      await snap('return', { tick: hold.tick, replay: 0, grime: hold.grime }, false);
      await play(230, { ...tuck, left: true });
      await snap('fall', { phase: 4, riverBest: best, newBest: 0 });
      await play(1, { north: true });
      const rewind = (await read()).tick - tick;
      assert.ok(rewind > 0);
      if (rewind >= 3) await play(Math.floor(rewind / 3), { north: true });
      if (rewind % 3) await play(rewind % 3, { left: true });
      await snap('back', { ...match, reviewing: 1, practice: 1, visor });
      await play(1, { south: true });
      await play(hold.tick - tick, tuck);
      await snap(
        'repeat',
        {
          tick: hold.tick,
          practice: 1,
          distance: hold.distance,
          grime: hold.grime,
          redGrime: hold.redGrime,
          velocity: hold.velocity,
        },
        false,
      );
      await tap('east');
      await snap('routes', { phase: 0, afterRain: 0, river: 0 }, false);
      await cart.close();
      cart = null;
      const restored = await launch(true);
      assert.equal(restored.riverBest, best);
      await play(1540, tuck);
      await snap('lose', { phase: 3, afterRain: 1, riverBest: best, newBest: 0 });
      await tap('west');
      await tap('up');
      await tap('north');
      await snap('direct', { phase: 0, direct: 1, river: 1, afterRain: 1, riverBest: 0 });
      await play(1, { south: true });
      await play(365, tuck);
      await play(30, { ...tuck, right: true });
      await play(1115, tuck);
      const direct = await snap('win', { phase: 2, direct: 1, afterRain: 1, riverPasses: 1, newBest: 1 });
      assert.ok(direct.riverTime === direct.riverBest && direct.riverTime !== best);
    }
  } else if (wire) {
    const loss = want('loss');
    const all = want('all');
    await go(65, tuck, 'shadow');
    await go(141, tuck, 'near');
    await go(176, tuck, 'passed');
    await go(208, tuck, 'lip');
    await go(253, loss ? tuck : pedal, 'air');
    await go(283, loss ? tuck : pedal, 'load');
    await go(315, tuck, 'land');
    if (tour) await go(318, { ...tuck, l: true });
    await go(424, tuck, 'chase');
    await go(496, tuck, 'soar');
    await go(535, all ? pedal : tuck, 'level');
    await go(573, all ? pedal : tuck, 'roll');
    await go(619, tuck, 'slope');
    if (tour) await go(622, { ...tuck, r: true });
    await go(734, tuck, 'wheel');
    await go(806, tuck, 'shelf');
    await go(858, all ? pedal : tuck, 'leap');
    await go(908, tuck, 'summit');
    if (tour) await go(911, { ...tuck, r: true });
    await go(1042, tuck, 'across');
    await go(1118, tuck, 'line');
    if (tour) await go(1121, { ...tuck, l: true });
    await go(1192, tuck, 'exit');
    await go(1247, tuck, 'rise');
    await go(1287, all ? pedal : tuck, 'cross');
    await go(1336, tuck, 'final');
    await go(1365, tuck, 'runout');
    await go(1404, tuck, 'home');
    if (tour) {
      await go(1512, {});
      await go(1534, { l: true });
      await go(1542, {});
      await go(1546, { l: true });
      await go(1608, { down: true }, 'replay');
      await go(1663, { left: true }, 'pair');
      await go(1676, { right: true });
      await go(1737, {}, 'flag');
      await go(1784, {}, 'finish');
      await go(1785, { south: true });
      await go(1872, {}, 'returned');
    }
    if (film)
      await call(
        'frame',
        { op: 'video', steps, frames: tick + before, path: join(dir, name + '-' + gpu + '.mp4') },
        cart.session,
      );
    const result = await snap('result', {
      highWire: 1,
      river: 1,
      phase: loss ? 3 : 2,
      replay: 0,
      riverPasses: loss ? 1 : 4,
      trailPumps: loss ? 0 : all ? 4 : 1,
      newBest: loss ? 0 : 1,
      trailFastest: 0,
    });
    if (loss) assert.ok(result.riverGap < -0.8 && !result.riverBest);
    else {
      assert.ok(all ? result.riverGap > 3.2 : result.riverGap > 0 && result.riverGap < 0.32);
      assert.equal(result.riverTime, result.riverBest);
    }
    if ((photos || full) && !loss && Math.abs(result.riverGap) <= 2.25) await checkPhoto(result);
    if (full && !loss) {
      const best = result.riverBest;
      await tap('west');
      await snap('rain', { phase: 0, river: 1, highWire: 0, afterRain: 1, riverBest: 0 });
      await tap('west');
      await snap('other', { phase: 0, river: 1, highWire: 0, afterRain: 0, riverBest: 0 });
      await tap('west');
      await snap('again', { phase: 0, river: 1, highWire: 1, riverBest: best });
      await play(185, { ...tuck, left: true });
      await snap('fall', { phase: 4, riverBest: best, newBest: 0, highWire: 1 });
      await play(5);
      await play(1414, tuck);
      await snap('lose', { phase: 3, riverBest: best, highWire: 1, newBest: 0, trailPumps: 0 });
      await tap('east');
      await snap('routes', { phase: 0, route: 6, river: 0, highWire: 0, trailFastest: 0 }, false);
      await cart.close();
      cart = null;
      const restored = await launch(true);
      assert.equal(restored.riverBest, best);
      await tap('north');
      await snap('direct', { phase: 0, direct: 1, river: 1, highWire: 1, riverBest: 0 });
      await tap('north');
      await snap('assisted', { phase: 0, direct: 0, river: 1, highWire: 1, riverBest: best }, false);
    }
  } else {
    await go(171, tuck, 'draft');
    if (tour) await go(174, { ...tuck, l: true });
    await go(407, tuck, 'crest');
    await go(550, tuck, 'city');
    if (tour) {
      await go(571, tuck, 'rim');
      await go(621, tuck, 'plunge');
    }
    await go(699, tuck, 'ledge');
    if (tour) await go(702, { ...tuck, r: true });
    await go(839, tuck, 'bend');
    if (tour) {
      await go(857, { ...tuck, l: true });
      await go(919, tuck, 'target');
      await go(922, { ...tuck, r: true });
    }
    await go(972, tuck, 'move');
    await go(994, { ...tuck, right: true }, 'side');
    await go(1046, tuck, 'water');
    await go(1101, tuck, 'sprint');
    await go(1115, tuck, 'lift');
    await go(1128, tuck, 'beam');
    await go(1189, tuck, 'finish');
    if (tour) {
      // Revisit the finish through the rider's replay controls. Holding
      // Display on a result starts a two-second run-in at half speed.
      await go(1254, {});
      await go(1276, { l: true });
      await go(1282, {});
      await go(1285, { l: true });
      await go(1324, { down: true }, 'orbit');
      await go(1362, { left: true }, 'stream');
      await go(1451, { left: true }, 'close');
      await go(1498, { right: true }, 'together');
      await go(1536, { right: true }, 'over');
      await go(1559, { r: true }, 'tele');
      await go(1577, {});
      await go(1578, { south: true });
      await go(1680, {}, 'returned');
    }
    if (film)
      await call(
        'frame',
        { op: 'video', steps, frames: tick + before, path: join(dir, name + '-' + gpu + '.mp4') },
        cart.session,
      );
    const result = await snap('photo', { river: 1, phase: 2, riverPasses: 1, newBest: 1, trailBest: 0 });
    assert.ok(result.riverGap > 0 && result.riverGap < 0.05);
    assert.equal(result.riverTime, result.riverBest);
    assert.equal(result.trailFastest, 0);
    await checkPhoto(result);
    if (full) {
      const best = result.riverBest;
      await play(22, { l: true });
      await play(38);
      await snap('replay', { replay: 1, practice: 0, river: 1 });
      await tap('south');
      await snap('back', {
        replay: 0,
        tick: result.tick,
        phase: 2,
        practice: 0,
        riverTime: best,
        riverBest: best,
      });
      // A cliff loss and a slower finish cannot replace the original win.
      await play(199, tuck);
      await play(174, { ...tuck, left: true });
      await snap('fall', { phase: 4, newBest: 0, riverBest: best, river: 1 });
      await play(4);
      await play(1184, tuck);
      await snap('second', { phase: 3, riverBest: best, newBest: 0, river: 1 });
      await tap('east');
      await snap('routes', { phase: 0, route: 6, river: 0, trailFastest: 0 }, false);
      await cart.close();
      cart = null;
      const cold = await launch(true);
      assert.equal(cold.riverBest, best);
      await tap('north');
      await snap('direct', { phase: 0, direct: 1, river: 1, riverBest: 0 });
      await play(945, tuck);
      await play(26, { ...tuck, right: true });
      await play(200, tuck);
      const other = await snap('directWin', {
        phase: 2,
        river: 1,
        direct: 1,
        riverPasses: 1,
        newBest: 1,
        trailFastest: 0,
      });
      assert.ok(other.riverGap > 0 && other.riverGap < 0.05 && other.riverBest === other.riverTime);
    }
  }
} finally {
  if (cart) await cart.close();
  rmSync(scratch, { recursive: true, force: true });
}
