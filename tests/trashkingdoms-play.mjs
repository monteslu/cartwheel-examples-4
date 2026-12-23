import {mkdirSync} from 'node:fs';
import assert from 'node:assert/strict';
import {openCart,ROOT,call} from './lib/romdev.mjs';
const dir=ROOT+'/out/gate/trashkingdoms';
mkdirSync(dir,{recursive:true});
for(const gpu of process.argv.length>2?process.argv.slice(2):['webgpu','gl']){
 const h=await openCart('trashkingdoms',{gpu,seed:42,tag:'trashkingdoms'});
 const shot=async(name,phase)=>{
   const s=await h.state();
   console.log(gpu,name,s['game.phase'],s['game.tick'],s['game.wind'],s['game.focus'],s['game.parries']);
   await h.shot(dir+'/'+name+'-'+gpu+'.png');
   assert.equal(s['game.phase'],phase);
   return s;
 };
 const press=async(button,n=5)=>{
   await call('input',{op:'set',ports:[{[button]:true}]},h.session);
   await h.step(2);
   await call('input',{op:'set',ports:[{}]},h.session);
   await h.step(n-2);
 };
 try{
   await h.step(80);
   await shot('title',0);
   if(gpu==='webgpu')for(const [i,name] of ['','cover','icon','background','logo',''].entries()){
     await h.command('gallery '+i);
     await h.step(3);
     if(name)await shot(name,0);
   }
   await press('south'); await shot('map',1);
   await press('down');assert.equal((await shot('fork',1))['game.route'],1);
   await press('up');await press('south');await shot('crew',2);
   await press('down');assert.equal((await shot('swap',2))['game.front'],1);
   await press('up');await press('south',38);await shot('stand',3);
   await h.step(18);const guard=await shot('guard',3);
   assert.ok(guard['game.wind']>0&&guard['game.wind']<=18);
   await press('south',19);assert.equal((await shot('parry',3))['game.parries'],1);
   await h.step(10);await shot("recoil",3);await h.step(30);await shot('attack',3);
   await press('east');assert.equal((await h.state())['game.lead'],1);
   await h.step(420);await shot('loot',4);
   await press('south');assert.equal((await shot('second',1))['game.stage'],1);
   await press('south');await shot('medic',2);
   // Input offsets from the formation confirmation. Negative offsets fire Royal Rush.
   // Play in batches so we can check the real controller path without polling for every swing.
   const rounds=[
     [59,112,176,-187,240,262,326,379,432],
     [59,120,-131,170,232,282,-293,343,393],
     [48,-59,106,164,222,-233,280,338],
     [70,-81,125,180,246,-257,301,367,433,-444,499,556,601,-612,658,703,760,-771]
   ];
   for(let stage=1;stage<=4;stage++){
     if(stage>1)await press('south');
     const start=h.frame+2;
     const taps=[0,...rounds[stage-1]].map(offset=>{
       const frame=start+Math.abs(offset);
       return {frame,buttons:[offset<0?'west':'south'],until:frame+2};
     });
     await h.timeline(taps.slice(0,1),start+34);
     if(stage===4)await shot('boss',3);
     if(stage===1)await shot('garden',3);
     await h.timeline(taps.slice(1),start+[0,560,520,480,940][stage]);
     if(stage===4)break;
     assert.equal((await h.state())['game.phase'],4);
     await press('right');await press('south');
   }
   assert.equal((await shot('victory',6))['game.parries'],32);
   await press('south');assert.equal((await h.state())['game.night'],1);
 }finally{await h.close();}
}
