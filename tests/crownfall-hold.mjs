// Check the motor requests even on hosts with no physical controller.
import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { mkdirSync, mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
import { openCart, call } from './lib/romdev.mjs';

function check(state, pad, held, count) {
  const cue = [[250,190,65], [80,240,55], [160,420,80]][count-1];
  assert.equal(state['game.held'], held);
  assert.equal(state['game.caught'], held === 180 ? -1 : pad);
  assert.deepEqual(state['cw.rumble'], [count,pad,...cue]);
}

if (process.argv.includes('--romdev')) {
  for (const gpu of ['gl', 'webgpu']) {
    const h = await openCart('crownfall', { gpu, seed:42, tag:'crownfall-hold' });
    try {
      await h.step(38);
      await call('input', { op:'set', ports:[{south:true}] }, h.session);
      for (const [held, count] of [[119,1],[120,2],[149,2],[150,3],[180,3]]) {
        await h.step(181 + held - h.frame);
        check(await h.state(), 0, held, count);
      }
      console.log('ok', gpu, 'two warnings and automatic release');
    } finally { await h.close(); }
  }
} else {
  mkdirSync('out/gate', { recursive:true });
  const dir = mkdtempSync('out/gate/hold-');
  function run(pad, release) {
    const buttons = {buttons:['south']};
    const input = [{frame:40, ...(pad ? {['pad'+(pad+1)]:buttons} : buttons)}];
    if (release) input.push({frame:release, buttons:[]});
    writeFileSync(dir+'/input.json', JSON.stringify(input));
    execFileSync(process.execPath, ['deps/cartwheel-engine/tools/run-cart.mjs', '--app', 'crownfall',
      '--host', 'native', '--exe', 'build/native/games/crownfall/crownfall', '--simulate',
      '--seed', '42', '--frames', '361', '--input', dir+'/input.json', '--state', dir+'/state.json'],
    {env:{...process.env, CW_WORKERS:'0', CW_STATE_TRACE:dir+'/trace', CW_TRACE_FIELDS:'game.held game.caught cw.rumble'}});
    return readFileSync(dir+'/trace','utf8').trim().split('\n').map(line => JSON.parse(line).state);
  }
  for (let pad = 0; pad < 4; pad++) {
    const trace = run(pad);
    for (let held = 0; held <= 180; held++)
      check(trace[180+held], pad, held, held < 120 ? 1 : held < 150 ? 2 : 3);
  }
  for (const frame of [301,331]) {
    const trace = run(0, frame);
    assert.equal(trace[frame-1]['game.caught'], -1);
    assert.deepEqual(trace[330]['cw.rumble'], trace[frame-2]['cw.rumble']);
  }
  console.log('ok all four corners, automatic release and two early releases');
}
