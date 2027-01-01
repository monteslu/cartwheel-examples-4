import { mkdirSync } from 'node:fs';
import assert from 'node:assert/strict';
import { call, openCart, ROOT } from './lib/romdev.mjs';
import { trace, rideTo, runMovie } from './foreshore-trace.mjs';

const dir = ROOT + '/out/gate/foreshore';
mkdirSync(dir, { recursive: true });
const film = process.argv.includes('--film');
const windows = trace('foreshore-slalom');
const cameras = new Set([37,65,110,183,225,282,316,343,391]);
const input = (i) => cameras.has(i) ? { ...windows[i], north:true } : windows[i];
const hosts = process.argv.slice(2).filter(value=>!value.startsWith('--'));
for(const gpu of hosts.length ? hosts : ['gl','webgpu']) {
  const h=await openCart('foreshore',{gpu,tag:'foreshore-slalom'});
  const play=async (frames,keys={})=>{
    await call('input',{op:'set',ports:[keys]},h.session);
    await h.step(frames);
  };
  const check=async (name,expect={},capture=true)=>{
    const s=await h.state();
    console.log(gpu,name,s['game.ticks'],s['game.gates'],s['game.centres'],s['game.points'],
      s['game.clock'],s['game.missed'],s['game.split'],s['game.camera']);
    if(capture)await h.shot(dir+'/'+name+'-'+gpu+'.png');
    for(const [key,value] of Object.entries(expect)) {
      assert.equal(s['game.'+key],value,name+' '+key);
    }
    return s;
  };
  const gold={phase:2,mode:3,ticks:2483,clock:2483,missed:0,centres:15,gates:16,
    close:0,exits:2,camera:0,points:16625,medal:3,trialBest:2483,hasGhost:1};
  try {
    await play(15);
    if(film) {
      const opening=[{frames:53},{frames:4,left:true},{frames:32},
        {frames:4,left:true},{frames:109},{frames:1,south:true}];
      await runMovie(h,dir+'/slalom-'+gpu+'.mp4',opening,windows.length,171,input);
      await check('gold',gold,false);
      continue;
    }
    await play(3,{left:true});
    await play(3);
    await check('solo',{phase:0,mode:2},false);
    await play(3,{left:true});
    await play(3);
    const initial=await check('select',{phase:0,mode:3});
    await play(1,{south:true});
    let tick=0;
    for(const [name,end,expect] of [
      ['wands',157,{gates:0}], ['timing',170], ['clean',183,{gates:1,centres:1}],
      ['switch',258], ['apex',275], ['lens',286], ['carve',291,{gates:2,centres:2}],
      ['coastal',464], ['sector',678], ['slalom',833], ['halftime',1328,{gates:8}],
      ['timedSlide',1467], ['narrow',1935], ['sweepers',2222], ['last',2421],
      ['gold',windows.length*6,gold],
    ]) {
      tick=await rideTo(h,input,tick,end);
      const s=await check(name,{mode:3,missed:0,...expect});
      if(name==='gold'){
        assert.equal(s['game.trialCount'],initial['game.trialCount']+1);
        assert.equal(s['game.wins'],initial['game.wins']);
        assert.equal(s['game.best'],initial['game.best']);
      } else {
        assert.equal(s['game.clock'],end);
        assert.equal(s['game.ticks'],end);
      }
    }
    // Try the same approach, this time going wide of gate one.
    await play(6);
    await play(1,{south:true});
    await check('againSlalom',{ticks:0,gates:0,medal:0,missed:0,trialBest:2483,clock:0},false);
    await play(12,{left:true,south:true});
    await play(159,{south:true});
    await check('brush',{ticks:171,gates:0});
    await play(4,{south:true});
    const bent=await check('bent',{ticks:175,gates:1,missed:1});
    assert.deepEqual(bent['cw.rumble'].slice(1),[0,484,160,141]);
    await play(17,{south:true});
    const miss=await check('wide',{ticks:192,gates:1,missed:1,clock:342,phase:1});
    assert.equal(miss['game.split'],150);
    assert(Math.abs(miss['game.ghostDelta']-150)<=1);
    assert.deepEqual(miss['cw.rumble'].slice(1),[0,112,180,38]);
    await play(2,{east:true});
    await play(4);
    await play(1,{south:true});
    await rideTo(h,input,0,183);
    await check('ghost',{ticks:183,clock:183,gates:1,missed:0,split:0,centres:1,hasGhost:1,ghostShown:0});
    await play(2,{east:true});
    await play(3,{right:true});
    await check('homeSlalom',{mode:2,phase:0,medal:0,trialBest:2483},false);
  } finally {
    await h.close();
  }
}
