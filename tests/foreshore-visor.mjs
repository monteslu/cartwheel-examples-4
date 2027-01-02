// The inside camera follows a real head. The right stick can look
// around without steering or altering the input trace.
import assert from 'node:assert/strict';
import { mkdirSync } from 'node:fs';
import { openCart, ROOT, call } from './lib/romdev.mjs';
import { race, rideTo, runMovie, trace } from './foreshore-trace.mjs';

const dir = ROOT + '/out/foreshore-visor/';
mkdirSync(dir, { recursive: true });
const gpu = process.argv[2] || 'webgpu';
const film = process.argv.includes('--film');
const quick = process.argv.includes('--quick');
const rain = process.argv.includes('--rain');
const line = rain ? trace('foreshore-squall') : race;
const finish = rain ? 2733 : 2714;
const h = await openCart('foreshore', { gpu, seed: 23, tag: 'foreshore-visor' });
const play = async (n, buttons = {}) => {
  await call('input', { op: 'set', ports: [buttons] }, h.session);
  await h.step(n);
};
const shot = async (name, inside = true) => {
  const s = Object.fromEntries(Object.entries(await h.state()).map(([k, v]) => [k.slice(5), v]));
  console.log(name, s.phase, s.ticks, s.visor, s.camera, s.eyeHeight, s.headTurn, s.headDip, s.helmetGap);
  await h.shot(dir + name + '-' + gpu + '.png');
  if (inside) {
    assert.equal(s.visor, 1);
    assert.ok(Math.abs(s.helmetGap - 0.014) < 0.0001, 'lens clear of shell');
    assert.ok(s.eyeHeight > 0.16 && s.eyeHeight < 2.2, 'lens above pavement');
  } else assert.equal(s.helmetGap, 0);
  return s;
};
const press = (i) => ({ ...line[i], ...(i === 0 ? { down: true } : {}) });
// This filmed run uses the same racing line as the uncut visor test.
// Follow the board at the launch, glance at the deck on the straight,
// check the car flank, ride outside through the paired slide, then
// check over a shoulder before dropping into the harbour.
const filmControls = (i) => {
  const window = (start, end) => {
    if (i < start || i >= end) return 0;
    return Math.min(1, (i - start + 1) / 4, (end - i) / 4);
  };
  const rx = -0.28 * window(43, 50) + 0.412 * window(163, 170) - 0.238 * window(290, 299);
  const ry = window(18, 30) + 0.063 * window(43, 50);
  return {
    ...line[i],
    ...([12, 94, 147, 191, 263, 319, 351].includes(i) ? { down: true } : {}),
    ...([99, 121, 204].includes(i) ? { north: true } : {}),
    ...(i >= 380 && i < 393 ? { r: true } : {}),
    ...(rx || ry ? { axes: { rx, ry } } : {}),
  };
};
try {
  await play(15);
  if (process.argv.includes('--shore')) {
    if (rain) {
      await play(2, { north: true });
      await play(3);
    }
    await play(1, { south: true });
    let t = 0;
    for (const [to, rx, ry] of [
      [96, 0.98, 0.38],
      [432, 0.72, 0.26],
      [672, 0.88, 0.42],
      [864, 1, 0.363],
      [1020, 0.81, 0.311],
      [1440, 0.956, 0.24],
      [1902, 0.832, 0.27],
      [2208, 0.899, 0.213],
      [2460, 0.91, 0.203],
      [2562, 0.804, 0.107],
      [2652, 0.736, 0.029],
    ]) {
      t = await rideTo(h, press, t, to - 30);
      while (t < to) {
        await play(6, { ...press(t / 6), axes: { rx, ry } });
        t += 6;
      }
      const s = await shot((rain ? 'storm-' : 'coast-') + t);
      assert.equal(s.ticks, t);
      assert.ok(s.headTurn > 0.48);
      await play(6, press(t / 6));
      t += 6;
    }
    await rideTo(h, press, t, finish);
  } else if (!film && rain) {
    await play(2, { north: true });
    await play(3);
    await play(1, { south: true });
    let t = 0;
    for (const to of [
      12, 40, 85, 167, 287, 296, 300, 308, 360, 449, 481, 518, 676, 805, 827, 997, 1272, 1798, 2177, 2652,
      2733,
    ]) {
      if (quick && to > 518) break;
      t = await rideTo(h, press, t, to);
      const s = await shot('squall-' + t, t < finish);
      console.log('squall', s.ticks, s.beads, s.merged, s.splashes, s.sprayHit);
      assert.equal(s.ticks, to);
      assert.equal(s.mode, 4);
      assert.ok(s.beads > 40 && s.beads <= 348);
      if (t > 360) assert.ok(s.merged > 0);
      if (t === 308) assert.ok(s.splashes === 1 && s.sprayHit < -0.04);
      if (t === 85) {
        await play(2, { start: true });
        await play(23);
        const hold = await h.state();
        assert.equal(hold['game.ticks'], t);
        assert.equal(hold['game.beads'], s.beads);
        assert.equal(hold['game.merged'], s.merged);
        await play(1, { start: true });
        assert.equal((await h.state())['game.ticks'], t);
      }
    }
  } else if (!film) {
    await play(18, { south: true });
    assert.equal((await shot('start', false)).visor, 0);
    await play(20, { south: true, north: true });
    await play(2, { south: true });
    await play(26, { south: true, down: true, axes: { rx: -1 } });
    const left = await shot('look-left');
    assert.ok(left.headTurn < -0.9);
    await play(36, { south: true, axes: { rx: 1 } });
    const right = await shot('look-right');
    assert.ok(right.headTurn > 0.9);
    await play(38, { south: true, axes: { ry: 1 } });
    assert.ok((await shot('deck')).headDip > 0.9);
    await play(24, { south: true, axes: { ry: -0.81 } });
    assert.ok((await shot('sky')).headDip < -0.5);
    await play(10, { south: true, r: true });
    assert.equal((await shot('back', false)).visor, 1);
    await play(12, { south: true });
    assert.equal((await shot('return')).camera, 1);
    await play(9, { north: true });
    const trucks = await shot('trucks', false);
    assert.equal(trucks.visor, 0);
    assert.equal(trucks.camera, 1);
    await play(2, { east: true });
    await play(4);
    await play(1, { south: true });
    let t = 0;
    for (const to of [
      38, 96, 165, 279, 292, 296, 300, 378, 458, 480, 496, 552, 660, 826, 1014, 1392, 1770, 2140, 2452, 2646,
      2714,
    ]) {
      if (quick && to > 552) break;
      t = await rideTo(h, press, t, to);
      const s = await shot('open-' + t, t < 2714);
      assert.equal(s.ticks, to);
      assert.equal(s.phase, to < 2714 ? 1 : 2);
    }
    if (quick) {
      await play(90, { right: true, south: true });
      await play(128, { right: true, south: true });
      const over = await shot('bank', false);
      assert.ok(over.phase > 2);
      await play(3);
      await play(4, { south: true });
      await play(8);
      await shot('retry');
    }
  } else {
    await runMovie(
      h,
      dir + 'ride-' + gpu + '.mp4',
      [
        ...(rain ? [{ frames: 7 }, { frames: 1, north: true }] : []),
        { frames: 75 },
        { frames: 1, south: true },
      ],
      line.length,
      103,
      filmControls,
    );
  }
  if (!quick) {
    const s = await h.state();
    assert.equal(s['game.phase'], 2);
    assert.equal(s['game.ticks'], finish);
    assert.equal(s['game.points'], rain ? 5450 : 4850);
    assert.equal(s['game.close'], 4);
    assert.equal(s['game.exits'], 4);
    await play(2, { down: true });
    const d = await h.state();
    assert.equal(d['game.visor'], 0);
    assert.ok(d['game.drill'] > 0);
  }
} finally {
  await h.close();
}
