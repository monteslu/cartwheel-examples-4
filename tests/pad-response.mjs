// One-tick presses and overlapping reversals. Pass --romdev to check both cart renderers.
import { execFileSync } from 'node:child_process';
import { mkdirSync, mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
import assert from 'node:assert/strict';
import { resolve } from 'node:path';

mkdirSync('out/gate', { recursive: true });
const dir = mkdtempSync('out/gate/pad-');
const input = dir + '/input.json';
const script = [
  [40, 'south'], [43], [140, 'right'], [141],
  [145, 'left'], [146, 'left', 'right'], [149],
  [151, 'east'], [152, 'east', 'south'], [153, 'east'], [154],
];
// Five diagonal taps from the seed-42 opening reach a corner of the founding home.
const house = [[40, 'south'], [42]];
for (let i = 140; i <= 152; i += 3) house.push([i, 'left', 'up'], [i+1]);
house.push([156, 'south'], [157]);
for (const [app, actions] of [['groundswell', script], ['rainfield', script], ['groundswell', house]]) {
  writeFileSync(input, JSON.stringify(actions.map(([frame, ...buttons]) => ({ frame, buttons }))));
  const gs = app === 'groundswell';
  const id = actions === house ? 'home' : app;
  const fields = actions === house ? 'game.pop game.walkers game.settlements ui.guard' : gs ? 'cursor.x cursor.z game.shaped_mine' : 'piece.x piece.z piece.rot input.moves input.drops';
  const trace = dir + '/' + id + '.jsonl';
  function run(gpu) {
    const file = dir + '/' + id + '-' + (gpu || 'native') + '.json';
    execFileSync(process.execPath, ['deps/cartwheel-engine/tools/run-cart.mjs', '--app', app,
      '--seed', '42', '--frames', '162', '--input', input, '--state', file,
      '--env', JSON.stringify(gs ? { GROUNDSWELL_STAGE: 'none' } : {}),
      ...(gpu ? ['--host', 'romdev', '--gpu', gpu, '--cart', resolve('build/cart-wgpu/carts/' + app + '.wasc')]
        : ['--host', 'native', '--simulate', '--exe', resolve('build/native/games/' + app + '/' + app)])],
    { stdio: 'inherit', env: { ...process.env, CW_WORKERS: '0', ...(gpu ? {} : { CW_STATE_TRACE: trace, CW_TRACE_FIELDS: fields }) } });
    return JSON.parse(readFileSync(file));
  }
  const native = run();
  const frames = new Map(readFileSync(trace, 'utf8').trim().split('\n').map(line => {
    const { frame, state } = JSON.parse(line);
    return [frame, state];
  }));
  const at = n => frames.get(n);
  if (actions === house) {
    assert.equal(at(156)['game.settlements'], at(155)['game.settlements'] - 1);
    assert.equal(at(156)['game.walkers'], at(155)['game.walkers'] + 1);
    assert.equal(at(156)['game.pop'], at(155)['game.pop']);
    assert.equal(at(156)['ui.guard'], 0);
  } else {
    const x = gs ? 'cursor.x' : 'piece.x', z = gs ? 'cursor.z' : 'piece.z';
    for (const n of [140, 145, 146, 147, 148, 149]) {
      const step = n === 145 ? 0 : 1;
      assert.equal(at(n)[x] - at(139)[x], step, app + ' x at ' + n);
      assert.equal(at(n)[z] - at(139)[z], gs && step ? -1 : 0, app + ' z at ' + n);
    }
    if (gs) {
      const shaped = n => at(n)['game.shaped_mine'];
      assert.ok(shaped(151) > shaped(150) && shaped(152) > shaped(151));
      assert.equal(shaped(153), shaped(152), 'releasing raise must not dig again');
    } else {
      assert.equal(at(151)['piece.rot'], 1);
      assert.equal(at(152)['input.drops'], 1);
    }
  }
  if (process.argv.includes('--romdev')) for (const gpu of ['gl', 'webgpu']) {
    const cart = run(gpu);
    for (const k of [...fields.split(' '), 'game.hash']) assert.equal(cart[k], native[k], app + ' ' + gpu + ' ' + k);
  }
  console.log('ok', app, actions === house ? 'single press releases residents' : 'one-tick taps and overlapping presses');
}
