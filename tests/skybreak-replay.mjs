import assert from 'node:assert/strict';
import { mkdirSync } from 'node:fs';
import { call, openCart, ROOT } from './lib/romdev.mjs';

const dir = ROOT + '/out/gate/skybreak';
mkdirSync(dir, { recursive: true });
const gpu = process.argv[2] || 'webgpu';
const h = await openCart('skybreak', { gpu, seed: 42, tag: 'skybreak' });
const play = async (n, buttons = {}) => {
  await call('input', { op: 'set', ports: [buttons] }, h.session);
  await h.step(n);
};
const shot = async (name) => {
  await h.shot(dir + '/' + name + '-' + gpu + '.png');
  const state = await h.state();
  console.log(name, ...['tick', 'phase', 'mode', 'replay', 'replayRun', 'replayHUD', 'points'].map(
    k => state['game.' + k]));
  return state;
};
const ride = { south: true };
try {
  await play(15);
  await play(3, ride);
  await play(4);
  await play(3, { down: true });
  await play(3);
  await play(3, { r: true });
  await play(3);
  await play(126, ride);
  await play(11, { ...ride, left: true });
  await play(26, ride);
  await play(3, { ...ride, west: true });
  await play(16, { ...ride, north: true, right: true });
  await play(9, ride);
  await play(4, { ...ride, down: true });
  await play(21, { ...ride, l: true });
  const waiting = await h.state();
  assert.equal(waiting['game.hidden'], 0);
  assert.equal(waiting['game.replay'], 0);
  await play(1, { ...ride, l: true });
  const live = await shot('review');
  assert.equal(live['game.replay'], 1);
  assert.equal(live['game.points'], 1700);
  await play(12, { north: true });
  const frame = await shot('review-air');
  assert.equal(frame['game.tick'], live['game.tick'] - 34);
  await play(2, { l: true });
  await play(24, { right: true });
  assert.equal((await shot('profile'))['game.replayHUD'], 0);
  await play(56, { left: true });
  await shot('review-tail');
  await play(2, { r: true });
  assert.equal((await shot('telephoto'))['game.lens'], 1);
  await play(2);
  await play(2, { r: true });
  assert.equal((await shot('review-trackside'))['game.lens'], 2);
  await play(2);
  await play(2, { r: true });
  assert.equal((await h.state())['game.lens'], 0);
  await play(58, { left: true });
  await shot('review-cliff');
  await play(19, { right: true, up: true });
  const close = await shot('review-close');
  assert.equal(close['game.tick'], frame['game.tick']);
  if (process.argv.includes('--video')) {
    const steps = [[52,{ right: true }],[38,{right:true,down:true}],[12,{}],[2,{west:true}],[70,{}]]
      .map(([frames,buttons])=>({frames,input:{ports:[buttons]}}));
    await call('frame',{op:'video',frames:174,steps,path:dir+'/orbit-'+gpu+'.mp4'},h.session);
  } else {
    await play(2, { west: true });
    await play(70);
  }
  const end = await shot('review-end');
  assert.equal(end['game.replayRun'], 0);
  assert.equal(end['game.tick'], live['game.tick']);
  await play(11, { north: true });
  await play(1, ride);
  const resumed = await shot('review-live');
  assert.equal(resumed['game.replay'], 0);
  for (const k of ['tick','distance','speed','x','points','gates','checkpoint','hidden','camera','practice','whips'])
    assert.equal(resumed['game.'+k], live['game.'+k], k);
  assert.equal(resumed['game.practice'], 0);
  assert.equal(resumed['game.lens'], 0);
  await play(6, ride);
  assert.equal((await h.state())['game.tick'],live['game.tick'] + 6);
  await play(3, { east: true });
  await play(4);
  await play(200, ride);
  await play(72);
  const fall = await shot('replay-crash');
  assert.equal(fall['game.phase'], 4);
  await play(24, { l: true });
  const past = await shot('replay-before');
  assert.ok(past['game.tick'] < fall['game.tick']);
  assert.equal(past['game.replayRun'], 1);
  await play(2, { east: true });
  const back = await h.state();
  assert.equal(back['game.tick'], fall['game.tick']);
  assert.equal(back['game.phase'], 4);
  await play(10, { north: true });
  assert.equal((await h.state())['game.reviewing'], 1);
} finally {
  await h.close();
}
