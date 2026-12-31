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
const shot=async(name)=>{
  await h.shot(dir+'/'+name+'-'+gpu+'.png');
  const s=await h.state();
  console.log(name,...['tick','phase','kick','whips','pumped','sideways','points'].map(k=>s['game.'+k]));
  return s;
};
const ride={south:true}, launch={...ride,west:true}, kick={...ride,north:true,right:true};
const takeoff=[[126,ride],[11,{...ride,left:true}],[26,ride],[3,launch],[16,kick]];
try{
  await play(15);
  await play(3,ride);
  await play(4);
  await play(3,{down:true});
  await play(3);
  await play(3,{r:true});
  await play(3);
  for(const [n,buttons] of takeoff) await play(n,buttons);
  assert.ok((await shot('whip-air'))['game.kick']>.8);
  await play(21,kick);
  await play(8,ride);
  const bad=await shot('skid');
  assert.equal(bad['game.whips'],0);
  assert.ok(bad['game.sideways']>0);
  await play(3,{east:true});
  await play(4);
  const run=takeoff.concat([[9,ride],[4,{...ride,down:true}],[32,ride]]);
  if(process.argv.includes('--video')){
    const steps=run.map(([frames,buttons])=>({frames,input:{ports:[buttons]}}));
    await call('frame',{op:'video',frames:227,steps,path:dir+'/whip-'+gpu+'.mp4'},h.session);
  }else{
    for(const [n,buttons] of run) await play(n,buttons);
  }
  const good=await shot('whip-pump');
  assert.equal(good['game.whips'],1);
  assert.equal(good['game.sideways'],0);
  assert.ok(good['game.pumped']>0);
  assert.equal(good['game.points'],1700);
}finally{
  await h.close();
}
