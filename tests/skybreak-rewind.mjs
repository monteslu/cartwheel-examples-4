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
  console.log(name, ...['tick','phase','reviewing','practice','cleared','checkpoint'].map(k => state['game.'+k]));
  return state;
};
const ride = { south:true }, jump = { ...ride, west:true }, rewind = {north:true};
try {
  await play(15);
  await play(3,ride);
  await play(4);
  await play(140,ride);
  const steps = [[60,ride],[62,{}],[36,rewind],[18,{}],[6,{left:true}],[6,{right:true}],[19,{}],[45,ride],[11,{...ride,left:true}],[27,ride],[3,jump],[49,ride]];
  if (process.argv.includes('--video')) {
    const inputs = steps.map(([frames,buttons])=>({frames,input:{ports:[buttons]}}));
    await call('frame',{op:'video',frames:inputs.reduce((a,x)=>a+x.frames,0),steps:inputs,path:dir+'/rewind-'+gpu+'.mp4'},h.session);
  } else {
    for (const [i,[frames,buttons]] of steps.entries()) {
      await play(frames,buttons);
      if (i===1) assert.equal((await shot('before-rewind'))['game.phase'],4);
      if (i===3) {
        const paused = await shot('rewind');
        assert.equal(paused['game.reviewing'],1);
        assert.equal(paused['game.tick'],81);
      }
      if (i===4) assert.equal((await h.state())['game.tick'],75);
      if (i===6) assert.equal((await h.state())['game.tick'],81);
    }
  }
  const after=await shot('second-chance');
  assert.equal(after['game.practice'],1);
  assert.equal(after['game.reviewing'],0);
  assert.equal(after['game.cleared'],1);
  assert.equal(after["game.gates"],1);
  assert.equal(after['game.phase'],1);
  await play(3,{east:true});
  await play(4);
  await play(60,{south:true,left:true});
  await play(32,rewind);
  const start = await shot('rewind-start');
  assert.equal(start['game.tick'],0);
  assert.equal(start['game.checkpoint'],0);
  await play(3,{east:true});
  await play(3);
  await play(4,ride);
  const fresh = await h.state();
  assert.equal(fresh['game.practice'],0);
  assert.equal(fresh['game.reviewing'],0);
} finally {
  await h.close();
}
