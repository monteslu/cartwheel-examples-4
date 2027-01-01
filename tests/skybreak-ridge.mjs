import { mkdirSync, readFileSync } from 'node:fs';
import assert from 'node:assert/strict';
import { call, openCart, ROOT } from './lib/romdev.mjs';
const dir=ROOT+'/out/gate/skybreak';
mkdirSync(dir,{recursive:true});
const gpu=process.argv[2] || 'webgpu';
const h=await openCart('skybreak',{gpu,seed:42,tag:'skybreak'});
const play=async(frames,buttons={})=>{
  await call('input',{op:'set',ports:[buttons]},h.session);
  await h.step(frames);
};
const tape='.'+readFileSync(ROOT+'/tests/skybreak-vertigo.inputs','utf8').trim();
function steps(input){
  return Array.from(input.matchAll(/(.)\1*/g),([run])=>({
    frames:run.length,input:{ports:[{south:true,left:/[lL]/.test(run),right:/[rR]/.test(run),west:/[lr_]/.test(run)}]},
  }));
}
try {
  await play(15);
  await play(3,{south:true});
  await play(5);
  for(const b of [{right:true},{right:true},{l:true}]){
    await play(3,b); await play(4);
  }
  assert.equal((await h.state())['game.route'],2);
  if(process.argv.includes('--video')){
    await call('frame',{op:'video',frames:900,steps:steps(tape.slice(0,900)),path:dir+'/ridge-'+gpu+'.mp4'},h.session);
  }else{
    let prev=0;
    for(const frame of [15,55,108,152,179,195,232,262,296,362,450]){
      let cursor=h.frame;
      const entries=steps(tape.slice(prev,frame)).map(({frames,input})=>{
        const start=cursor;
        cursor+=frames;
        const buttons=Object.keys(input.ports[0]).filter(key=>input.ports[0][key]);
        return {frame:start,until:cursor,buttons};
      });
      await h.timeline(entries,cursor);
      await h.shot(dir+'/ridge-'+frame+'-'+gpu+'.png');
      const state=await h.state();
      console.log(frame,state['game.distance'],state['game.phase']);
      assert.equal(state['game.phase'],1);
      prev=frame;
    }
  }
  const result=await h.state();
  assert.ok(result['game.cleared']>0);
  assert.equal(result['game.phase'],1);
}finally{
  await h.close();
}
