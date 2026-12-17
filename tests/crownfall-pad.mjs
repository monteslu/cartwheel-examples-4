// Play the opening serve, aim and release, then bring the other three pads in together.
// Capture the actual shipped renderer and require both hosts to agree on game state.
import { mkdirSync } from 'node:fs';
import { openCart, ROOT, call } from './lib/romdev.mjs';
import assert from 'node:assert/strict';
const dir = ROOT + '/out/gate/crownfall';
mkdirSync(dir, { recursive: true });
const states = new Map();
for (const gpu of ['webgpu', 'gl']) {
  const h = await openCart('crownfall', { gpu, seed: 42, tag: 'crownfall' });
  const shot = async name => {
    const s = await h.state();
    assert.equal(s["arena.champion_overflow"], 0);
    assert.ok(s["arena.champion_vertices"] > 0);
    if (name !== "title") {
      assert.equal(s["arena.overflow"], 0);
      assert.ok(s["arena.triangles"] > 0);
      assert.equal(s["cw.three.undrawn"], 0);
    }
    const state = Object.fromEntries(Object.entries(s).filter(([k]) => /^(game|star|rail|human)\./.test(k)));
    if (states.has(name)) assert.deepEqual(state, states.get(name), name);
    states.set(name, state);
    console.log(gpu, name, JSON.stringify(state));
    await h.shot(dir + '/' + name + '-' + gpu + '.png');
    return s;
  };
  const pad = ports => call('input', { op: 'set', ports }, h.session);
  try {
    await h.step(90);
    assert.equal((await shot('title'))['game.playing'], 0);
    const f = h.frame + 2;
    await h.timeline([{ frame: f, buttons: ['south'], until: f + 4 }], f + 12);
    await shot('opening');
    await h.step(48);
    assert.equal((await shot('ready'))['game.playing'], 1);
    await pad([{ south: true }]);
    await h.step(104);
    await pad([{ south: true, up: true }]);
    await h.step(15);
    assert.equal((await shot('aim'))['game.caught'], 0);
    await pad([{}]);
    await h.step(15);
    const shotState = await shot('release');
    assert.equal(shotState['game.caught'], -1);
    assert.ok(shotState['star.x'] < 420 && shotState['star.y'] > 343);
    await h.step(25);
    await shot('impact');
    await h.step(50);
    await shot('runes');
    await pad([{ left: true }]);
    await h.step(7);
    await pad([{}]);
    await h.step(60);
    await shot("counter");
    await h.step(35);
    await shot("molotov");
    await h.step(12);
    const siege = await shot('siege');
    assert.ok(siege['game.broken'] > 0 && siege['game.returns'] > 0);
    await pad([{ right: true }, { left: true }, { right: true }, { left: true }]);
    await h.step(30);
    await pad([{}, {}, {}, {}]);
    const four = await shot('four');
    assert.equal(four['game.humans'], 4);
    assert.ok(four["game.p4_fire"] > 0);
    assert.ok(four['rail.1'] > 600);
    for (let i = 1; i <= 4; i++) assert.equal(four['human.' + i], 1);
    assert.ok(four['game.p1_size'] > 0 && four['game.p1_fire'] === 0);
    assert.ok(four["game.missed"] === 0 && four["game.claims"] >= 2);
    assert.ok(four['game.p1_ammo'] > 0);
    await pad([{ west: true }, {}, {}, {}]);
    await h.step(1);
    await pad([{}, {}, {}, {}]);
    await h.step(20);
    const bolt = await shot('bolt');
    assert.equal(bolt['game.p1_ammo'], four['game.p1_ammo'] - 1);
    await h.step(469);
    assert.ok((await shot('late'))['game.blocked'] > 0);
    const pipeline = await h.command("pipeline");
    console.log(gpu,"lighting",pipeline.passes.filter(p => p.ran).map(p => p.name).join(","));
    for (const pass of ["scene", "sky_env", "ssao", "bloom", "glints"])
      assert.ok(pipeline.passes.some(p => p.name === pass && p.ran), pass);
    assert.equal(pipeline.missing_states, "");
  } finally { await h.close(); }
}
