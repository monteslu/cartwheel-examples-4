// Search in the native rules loop, then replay the reduced pad sequence.
// --romdev adds both renderers. Use the same engine runner for input timing.
import { execFileSync } from 'node:child_process';
import { readFileSync, mkdirSync, mkdtempSync } from 'node:fs';
import assert from 'node:assert/strict';
import { resolve } from 'node:path';

const read = file => JSON.parse(readFileSync(file, 'utf8'));
const run = (tool, args, extra = {}) => execFileSync(process.execPath,
  ['deps/cartwheel-engine/tools/' + tool + '.mjs', ...args],
  { stdio: 'inherit', env: { ...process.env, CW_WORKERS: '0', ...extra } });
mkdirSync('out/gate', { recursive: true });
const root = mkdtempSync('out/gate/search-');
for (const app of ['rainfield', 'groundswell']) {
  const dir = root + '/' + app;
  run('explore', ['tests/explore/' + app + '.json', dir]);
  const { plan, success } = read(dir + '/report.json');
  const frames = String(success.frame);
  const input = dir + '/replay.json';
  function replay(name, seed, gpu) {
    const file = dir + '/' + name;
    run('run-cart', ['--app', app, '--input', input, '--frames', frames, '--seed', String(seed),
      '--env', JSON.stringify(plan.env), '--state', file + '.json',
      ...(gpu ? ['--host', 'romdev', '--gpu', gpu, '--cart', resolve('build/cart-wgpu/carts/' + app + '.wasc'),
        '--shot', file + '.png'] : ['--host', 'native', '--exe', resolve(plan.exe), '--simulate'])],
      gpu ? {} : { CW_SIM_AUDIO: '1', CW_STATE_TRACE: file + '.jsonl',
        CW_TRACE_FIELDS: 'game.tick game.seed game.hash ' + plan.goal.field });
    return read(file + '.json');
  }
  const a = replay('a', plan.seed);
  replay('b', plan.seed);
  const trace = id => readFileSync(dir + '/' + id + '.jsonl', 'utf8').trim().split('\n');
  const b = trace('b');
  assert.equal(b.length, success.frame);
  const first = trace('a');
  assert.equal(first.length, b.length);
  first.forEach((line, i) => assert.equal(line, b[i], app + ' diverged at frame ' + (i + 1)));
  assert.equal(a[plan.goal.field], success.state[plan.goal.field]);
  if (app === 'groundswell') {
    assert.equal(a['game.seed'], plan.seed);
    assert.notEqual(replay('control', plan.seed + 1)['game.hash'], a['game.hash']);
  } else assert.equal(a['game.course'], 1);
  if (process.argv.includes('--romdev')) for (const gpu of ['gl', 'webgpu']) {
    const cart = replay(gpu, plan.seed, gpu);
    assert.equal(cart['cw.three.missing'], 0);
    assert.equal(cart['game.hash'], a['game.hash'], app + ' ' + gpu + ' replay hash');
    for (const field of ['game.seed', 'game.tick', plan.goal.field])
      assert.ok(Math.abs(cart[field] - a[field]) < 0.0001, app + ' ' + gpu + ' ' + field + ': ' + cart[field] + ' vs ' + a[field]);
  }
  console.log('ok', app, frames, 'frames, reduced replay at', input);
}
