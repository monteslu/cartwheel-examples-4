import { mkdirSync } from 'node:fs';
import assert from 'node:assert/strict';
import { openCart, ROOT, call } from './lib/romdev.mjs';
const dir = ROOT + '/out/gate/trashkingdoms';
mkdirSync(dir, { recursive: true });
const tour = process.argv.includes('--tour');
const tacticalVideo = process.argv.includes('--tactics-video');
const video = process.argv.includes('--video');
for (const gpu of video || tour || tacticalVideo
  ? ['webgpu']
  : process.argv.length > 2
    ? process.argv.slice(2)
    : ['webgpu', 'gl']) {
  const h = await openCart('trashkingdoms', { gpu, seed: 42, tag: 'trashkingdoms' });
  const shot = async (name, phase) => {
    const s = await h.state();
    console.log(
      gpu,
      name,
      s['game.phase'],
      s['game.tick'],
      s['map.clock'],
      s['map.zoom'],
      s['map.selected'],
      s['map.held'],
      s['map.moving'],
    );
    await h.shot(dir + '/' + name + '-' + gpu + '.png');
    assert.equal(s['game.phase'], phase);
    if ([1, 2, 3].includes(phase)) {
      assert.equal(s['board.skipped'], 0, name + ' has missing shader states');
      assert.ok(s['board.triangles'] > 40000, name + ' is missing the district mesh');
    }
    return s;
  };
  const press = async (button, n = 5) => {
    await call('input', { op: 'set', ports: [{ [button]: true }] }, h.session);
    await h.step(2);
    await call('input', { op: 'set', ports: [{}] }, h.session);
    await h.step(n - 2);
  };
  try {
    await h.step(80);
    await shot('title', 0);
    if (!video) {
      const browse = (button) =>
        h.timeline([{ frame: h.frame + 1, until: h.frame + 3, buttons: [button] }], h.frame + 5);
      await browse('west');
      for (const [i, knight] of ['honks', 'mabel', 'ruffles', 'fizz', 'buck', 'pip'].entries()) {
        const page = await shot(knight, 0);
        assert.equal(page['game.book'], 1);
        assert.equal(page['game.page'], i);
        await browse('right');
      }
      assert.equal((await h.state())['game.page'], 0);
      await browse('north');
      for (const [i, foe] of ['baron', 'whiskers', 'fuse', 'clawdia', 'brutus', 'grub'].entries()) {
        const page = await shot(foe, 0);
        assert.equal(page['game.raiders'], 1);
        assert.equal(page['game.page'], i);
        await browse('right');
      }
      await browse('north');
      assert.equal((await h.state())['game.raiders'], 0);
      await browse('east');
      assert.equal((await h.state())['game.book'], 0);
    }
    const hold = async (button, n) => {
      await call('input', { op: 'set', ports: [{ [button]: true }] }, h.session);
      await h.step(n);
      await call('input', { op: 'set', ports: [{}] }, h.session);
      await h.step(3);
    };
    await press('south');
    await shot('chapter', 7);
    await press('south');
    await shot('map', 1);
    await press('north');
    if (!video) {
      await press('west');
      assert.equal((await shot('crew', 1))['game.editing'], 1);
      await press('east');
    }
    const start = await h.state();
    await hold('up', 46);
    await press('south');
    await press('east');
    await hold('up', 19);
    await hold('right', 159);
    await shot('path', 1);
    await press('south');
    await press('east');
    await hold('down', 22);
    await hold('left', 13);
    await press('south');
    assert.equal((await shot('orders', 1))['map.clock'], start['map.clock']);
    if (video) {
      const steps = [];
      const hold = (frames, button) =>
        steps.push({ frames, input: { ports: [button ? { [button]: true } : {}] } });
      hold(36);
      hold(3, 'east');
      hold(23);
      hold(3, 'north');
      hold(57);
      hold(55, 'r');
      hold(43);
      hold(3, 'east');
      hold(70);
      hold(55, 'l');
      hold(40);
      hold(55, 'r');
      hold(168);
      const frames = steps.reduce((a, s) => a + s.frames, 0);
      await call('frame', { op: 'video', frames, steps, path: dir + '/march.mp4' }, h.session);
      assert.equal((await h.state())['game.phase'], 2);
      continue;
    }
    await press('east');
    await press('north', 68);
    assert.equal((await shot('march', 1))['map.moving'], 1);
    await hold('r', 56);
    await h.step(20);
    assert.equal((await shot('zoom', 1))['map.zoom'], 365);
    await h.step(20);
    await shot('stride', 1);
    await press('east', 30);
    await shot('swift', 1);
    await hold('l', 55);
    await h.step(75);
    await shot('capture', 1);
    await h.step(26);
    await shot('crossing', 1);
    await hold('r', 54);
    await h.step(14);
    await shot('bridge', 1);
    await h.step(46);
    await h.step(40);
    await shot('contact', 2);
    await h.step(80);
    await shot('fight', 3);
    if (tacticalVideo) {
      const steps = [];
      const tap = (button, delay) => {
        steps.push({ frames: 3, input: { ports: [{ [button]: true }] } });
        steps.push({ frames: delay, input: { ports: [{}] } });
      };
      tap('north', 36);
      tap('right', 12);
      tap('right', 25);
      tap('south', 36);
      tap('east', 20);
      tap('left', 30);
      tap('south', 36);
      tap('west', 36);
      tap('north', 65);
      tap('south', 53);
      tap('south', 39);
      tap('south', 53);
      tap('south', 7);
      tap('west', 152);
      const frames = steps.reduce((a, s) => a + s.frames, 0);
      await call(
        'frame',
        { op: 'video', frames, steps, path: dir + '/trashkingdoms-tactics.mp4' },
        h.session,
      );
      const end = await shot('recruit', 4);
      assert.equal(end['game.recruit'], 6);
      await press('west');
      await press('north');
      await press('west');
      assert.equal((await shot('muster', 1))['game.editing'], 1);
      continue;
    }
    await press('north');
    await press('right');
    await press('right');
    await press('south');
    const plan = await shot('target', 3);
    assert.equal(plan['game.tactics'], 1);
    assert.equal(plan['game.orders'], 1);
    await press('east');
    await press('left');
    await press('south');
    assert.equal((await shot('tactics', 3))['game.orders'], 2);
    await press('north');
    // Positive offsets guard, negative offsets spend the meter. Let the host run each battle in bulk.
    const duel = async (offsets, duration, boss = false) => {
      const f = h.frame;
      if (duration === 281) {
        await h.step(45);
        assert.ok((await shot('plunger', 3))['game.moves'] > 0);
        await h.step(9);
        await shot('suction', 3);
      }
      const timeline = offsets.map((t) => ({
        frame: f + Math.abs(t),
        until: f + Math.abs(t) + 2,
        buttons: [t > 0 ? 'south' : 'west'],
      }));
      if (boss) {
        await h.timeline(timeline.splice(0, 1), f + 101);
        await shot('stamp', 3);
        await h.step(9);
        const denied = await shot('denied', 3);
        assert.ok(denied['game.ruling'] > 0);
        assert.equal(denied['game.stamp'], 3);
      }
      await h.timeline(timeline, f + duration + 12);
      if (!boss) {
        if (duration === 281) await shot('banter', 4);
        assert.equal((await h.state())['game.phase'], 4);
        await press('south');
      }
    };
    const toClock = async (tick) => {
      const remaining = tick - (await h.state())['map.clock'];
      assert.ok(remaining >= 0);
      await h.step(remaining);
      assert.equal((await h.state())['map.clock'], tick);
    };
    await duel([65, 121, 163, 219, -229], 281);
    await hold('l', 55);
    await toClock(960);
    assert.equal((await shot('siege', 1))['map.held'], 3);
    await press('north');
    await press('east');
    await press('east');
    await hold('right', 196);
    await hold('down', 46);
    await press('south');
    await press('north');
    await toClock(1300);
    await h.step(120);
    await shot('bulldog', 3);
    await duel([69, 130, 191, -201, 252, 324], 381);
    await toClock(1510);
    await press('north');
    await press('east');
    await hold('right', 21);
    await hold('down', 46);
    await press('south');
    await press('north');
    await toClock(1680);
    await h.step(120);
    await duel([60, 118, 176, -186, 234, 292, 331], 413);
    await toClock(1810);
    await h.step(70);
    await shot('gate', 2);
    await h.step(50);
    await shot('boss', 3);
    await duel(
      [
        80, 135, 190, -200, 256, 311, 366, 432, -437, 498, 564, -629, 639, 684, 741, 786, -796, 843, 888, 954,
        999, -1008,
      ],
      1056,
      true,
    );
    assert.equal((await shot('victory', 6))['game.parries'], 29);
    await press('south');
    // Each row gives map contact time, combat duration and dated guards or rushes.
    const chapters = [
      [
        [472, 412, 58, 110, 161, 213, 251, 303, -313, 355],
        [795, 373, 60, 124, 188, -198, 252, 316],
        [1257, 310, 60, 107, 165, -175, 212, 259],
        [1275, 353, 54, 115, 161, 198, 259, -269],
        [1671, 677, 60, 115, 170, -180, 225, 280, 335, -366, 390, 445, 500, 555, -564, 610],
      ],
      [
        [468, 380, 58, 125, 181, -191, 257, 324],
        [788, 407, 45, 109, 158, -168, 222, 286, 350],
        [1253, 443, 54, 115, 161, -171, 222, 283, 344],
        [1257, 261, 45, 103, 146, -156, 204],
        [
          1732, 950, 71, 126, -136, 170, 236, 291, 335, -336, 401, 456, 500, -510, 566, 621, 666, -711, 745,
          790, 847, 892, -902,
        ],
      ],
      [
        [464, 562, 69, 121, 174, 226, 279, -289, 331, 369, 421, 473],
        [782, 446, 60, 113, 177, -187, 230, 283, 336, 389],
        [1234, 328, 54, 115, 161, -171, 222],
        [1257, 443, 49, 107, -117, 154, 212, 270, 328, -338, 386],
        [1671, 605, 60, 104, -114, 159, 214, 258, 313, -323, 368, 412, 467, -486, 522],
      ],
      [
        [460, 626, 69, 136, 189, 256, 309, -317, 358, 425, 492, 568, -578],
        [776, 419, 49, 98, 151, -161, 200, 253, 302, 361, -371],
        [1217, 499, 69, 119, 180, -190, 230, 291, 341, -396, 424],
        [1605, 319, 45, 103, -113, 146, 204, 262],
        [1915, 639, 60, 115, -125, 159, 214, 269, -286, 313, 368, 423, -461, 467, 522, 577],
      ],
      [
        [456, 430, 69, 136, 203, -213, 270, 337],
        [770, 574, 60, 113, 177, -187, 230, 294, 347, 411, -421, 464, 517],
        [1202, 492, 69, 130, 191, -201, 252, 313, 374, -396, 435],
        [1257, 389, 49, 107, 154, -164, 212, 259, 292],
        [1671, 625, 67, 122, -132, 177, 239, 294, -336, 349, 392, 447, 490, -500, 545],
      ],
    ];
    // A focused visual check still reaches the washer through ordinary squad orders.
    if (process.env.TK_THROUGH_WASH === '1') chapters.length = 1;
    for (const [idx, rows] of chapters.entries()) {
      const title = ['wash', 'court', 'fondue', 'freeze', 'luna'][idx];
      assert.equal((await shot(title + '-story', 7))['game.night'], idx + 1);
      await press('south');
      await press('north');
      await hold('up', 46);
      await press('south');
      await press('east');
      await hold('up', 19);
      await hold('right', 159);
      await press('south');
      await press('east');
      await hold('down', 21);
      await hold('right', 159);
      await press('south');
      await press('east', 25);
      await shot(title, 1);
      let recorded = 0;
      if (tour && idx >= 2) {
        const steps = [
          [32],
          [3, 'north'],
          [3, 'east'],
          [14],
          [53, 'r'],
          [48],
          [53, 'l'],
          [18],
          [3, 'east'],
          [48, 'r'],
          [43],
          [55, 'l'],
          [20],
          [3, 'east'],
          [45],
        ].map(([frames, button]) => ({ frames, input: { ports: [button ? { [button]: true } : {}] } }));
        recorded = steps.reduce((n, s) => n + s.frames, 0);
        await call(
          'frame',
          { op: 'video', frames: recorded, steps, path: dir + '/' + title + '-tour.mp4' },
          h.session,
        );
        assert.equal((await h.state())['map.zoom'], 100);
      } else await press('north');
      await toClock(435);
      await shot(title + '-first', 1);
      if (idx !== 3) {
        await press('north');
        await hold('right', 196);
        await hold('down', 46);
        await press('south');
        await press('north');
      }
      for (const [j, [clock, duration, ...offsets]] of rows.entries()) {
        const last = j === 4;
        if (idx === 3 && j === 2) {
          await toClock(860);
          assert.equal((await h.state())['game.progress'], 800);
          await press('north');
          await hold('right', 196);
          await hold('down', 46);
          await press('south');
          await press('north');
        }
        if (last) {
          await toClock(idx === 3 ? 1625 : 1450);
          await shot(title + '-escort', 1);
          await press('north');
          await press('east');
          await press('east');
          await hold('right', 23);
          await hold('up', 45);
          await press('south');
          await press('north');
        }
        await toClock(clock);
        if (last) {
          await h.step(70);
          const gate = await shot(title + '-gate', 2);
          assert.equal(gate['map.siege'], 900);
          if (idx < 2) assert.equal(gate['game.evidence'], 3);
        }
        await h.step(last ? 50 : 120);
        if (last || j === 0) await shot(title + (last ? '-boss' : '-bridge'), 3);
        // Video steps bypass the frame helper. The next timeline resynchronizes it.
        const f = h.frame + (j === 0 ? recorded : 0);
        await h.timeline(
          offsets.map((t) => ({
            frame: f + Math.abs(t),
            until: f + Math.abs(t) + 2,
            buttons: [t > 0 ? 'south' : 'west'],
          })),
          f + duration + 10,
        );
        if (last) await shot(title + '-win', 6);
        else assert.equal((await h.state())['game.phase'], 4);
        await press('south');
      }
    }
    assert.equal((await h.state())['game.night'], process.env.TK_THROUGH_WASH === '1' ? 2 : 6);
  } finally {
    await h.close();
  }
}
