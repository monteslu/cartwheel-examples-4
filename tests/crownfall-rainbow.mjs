// A solo opening that breaks the multiball stone and catches the drop.
import { mkdirSync } from 'node:fs';
import { openCart, ROOT } from './lib/romdev.mjs';
import assert from 'node:assert/strict';
const dir = ROOT + '/out/gate/crownfall';
mkdirSync(dir, {recursive:true});
for(const gpu of ['webgpu','gl']){
 const h=await openCart('crownfall',{gpu,seed:42,tag:'crown-prism'});
 try{
 await h.step(101);
 const f=h.frame+2;
 await h.timeline([{frame:f,buttons:['south'],until:f+4}],f+403);
 const s=await h.state();
 console.log(gpu,s['game.seed'],s['game.age'],s['game.rainbow']);
 await h.shot(dir+'/rainbow-'+gpu+'.png');
 assert.ok(s['game.rainbow']>500);
 await h.step(10);
 assert.equal((await h.state())['game.rainbow'],s['game.rainbow']-10);
 }finally{await h.close();}
}
