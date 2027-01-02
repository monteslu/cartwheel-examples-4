import { constants, copyFileSync, existsSync, mkdirSync, mkdtempSync, rmdirSync, unlinkSync } from 'node:fs';
import assert from 'node:assert/strict';
import { call, cartPath, openCart, ROOT } from './lib/romdev.mjs';
import { trace, rideTo, runMovie } from './foreshore-trace.mjs';

const dir = ROOT + '/out/gate/foreshore';
mkdirSync(dir,{recursive:true});
const previous=process.argv.find(arg=>arg.startsWith('--from-cart='))?.slice('--from-cart='.length);
const film=process.argv.includes('--film');
const gallery=process.argv.includes('--gallery');
const fast=trace('foreshore-slalom');
const chase=trace('foreshore-ghost');
const cameras=new Set([69,109,161,209,244,279,325,357,398]);
const input=(i)=>cameras.has(i)?{...chase[i],north:true}:chase[i];
const hosts=process.argv.slice(2).filter(value=>!value.startsWith('--'));
for (const gpu of hosts.length?hosts:['gl','webgpu']) {
  // SRAM follows the cart path. Use a private path to test an actual
  // shutdown and reload without changing the player's own leaderboard.
  const scratch=mkdtempSync(dir+'/reload-');
  const path=scratch+'/foreshore.wasc';
  // A deterministic seed deliberately clears a cart's persisted save.
  // Leave it unset so the second host receives the full run. The romdev
  // fixed-step host still advances one simulation tick per input frame.
  const load=()=>openCart('foreshore',{gpu,seed:null,tag:'foreshore-ghost',load:{path}});
  let h;
  const play=async(frames,keys={})=>{
    await call('input',{op:'set',ports:[keys]},h.session);
    await h.step(frames);
  };
  const check=async(name,expect,capture=false)=>{
    const s=await h.state();
    console.log(gpu,name,s['game.ticks'],s['game.gates'],s['game.ghostShown'],
      s['game.ghostDelta'],s['game.ghostDistance'],s['game.distance'],s['game.trialBest'],s['game.trialCount']);
    if(capture)await h.shot(dir+'/'+name+'-'+gpu+'.png');
    for(const [key,value] of Object.entries(expect))
      assert.equal(s['game.'+key],value,name+' '+key);
    return s;
  };
  const finish={phase:2,mode:3,ticks:2495,clock:2495,gates:16,centres:14,missed:0,
    points:16000,camera:0,exits:2,medal:3,hasGhost:1,trialBest:2483,ghostShown:0};
  const selectSlalom=async()=>{
    await play(17);
    await play(3,{left:true});
    await play(3);
    await play(3,{left:true});
    await play(5);
  };
  try {
    let priorLine=0;
    if(previous) {
      // Keep a ghost if the previous version wrote one. When it only
      // saved a time, a matching run should add a line to that record.
      copyFileSync(previous,path,constants.COPYFILE_FICLONE);
      h=await load();
      await selectSlalom();
      await play(1,{south:true});
      await rideTo(h,i=>fast[i],0,fast.length*6);
      const old=await check('previousBest',{phase:2,trialBest:2483,trialCount:1,clock:2483});
      priorLine=old['game.hasGhost']??0;
      if('game.hasGhost' in old)assert.equal(priorLine,1);
      await h.close();
      h=undefined;
    }
    copyFileSync(cartPath('foreshore'),path,constants.COPYFILE_FICLONE);
    h=await load();
    await selectSlalom();
    const before=await check('beforeLine',{mode:3,phase:0,ghostOn:1,hasGhost:priorLine,
      trialBest:previous?2483:0,trialCount:previous?1:0});
    await play(1,{south:true});
    await rideTo(h,i=>fast[i],0,fast.length*6);
    const won=await check('savedLine',{phase:2,trialBest:2483,hasGhost:1,clock:2483,ghostShown:0});
    assert.equal(won['game.trialCount'],before['game.trialCount']+1);
    await h.close();
    h=undefined;
    h=await load();
    await selectSlalom();
    assert.equal(h.loaded.saveRestored,true);
    await check('restoredLine',{mode:3,phase:0,ghostOn:1,hasGhost:1,trialBest:2483,trialCount:won['game.trialCount']});
    if(film) {
      const opening=[{frames:95},{frames:5,up:true},{frames:44},
        {frames:5,up:true},{frames:57},{frames:1,south:true}];
      await runMovie(h,dir+'/personal-best-'+gpu+'.mp4',opening,chase.length,168,input);
      await check('ghostFinish',finish,false);
      continue;
    }
    await play(8);
    await check('ghostMenu',{mode:3,phase:0,ghostOn:1,hasGhost:1},true);
    await play(2,{up:true});
    await play(6);
    await check('hideLine',{ghostOn:0,ghostShown:0});
    await play(3,{up:true});
    await play(3);
    await play(1,{south:true});
    await check('ghostLaunch',{ticks:0,hasGhost:1,ghostOn:1,ghostShown:0});
    let tick=0;
    for(const [name,end,expect] of [
      ['together',47,{ghostShown:0}],['firstSplit',192,{gates:1}],
      ['pursuit',318,{ghostShown:1}],['paceTruck',528,{camera:1,ghostShown:1}],
      ['paceTurn',633],['paceHigh',794,{camera:2}],['paceSlide',1264],
      ['paceGates',1733],['paceHarbour',2240],['ghostFinish',chase.length*6,finish],
    ]) {
      tick=await rideTo(h,input,tick,end);
      const s=await check(name,{mode:3,missed:0,hasGhost:1,ghostOn:1,trialBest:2483,...expect},name!=='together');
      if(name==='ghostFinish') {
        assert.equal(s['game.trialCount'],won['game.trialCount']+1);
        assert.equal(s['game.best'],before['game.best']);
        assert.equal(s['game.wins'],before['game.wins']);
        continue;
      }
      assert.equal(s['game.ticks'],end);
      if(end>=318) {
        assert(s['game.ghostDistance']>s['game.distance']+1.2);
        assert(s['game.ghostDelta']>0);
      }
      if(name==='pursuit') {
        // Toggle while moving, then resume on the same simulation tick.
        tick=await rideTo(h,i=>({...input(i),up:true}),tick,tick+6);
        await check('hideGhost',{ticks:324,ghostOn:0,ghostShown:0});
        tick=await rideTo(h,input,tick,tick+6);
        tick=await rideTo(h,i=>({...input(i),up:true}),tick,tick+6);
        await check('restoreGhost',{ticks:336,ghostOn:1,ghostShown:1});
      }
      if(gallery&&end>=633)break;
    }
    if(!gallery) {
      // Inspect a slower run after the result. Entering review or
      // skipping to a gate must not toggle the ghost or post a time.
      const done={...finish,trialCount:won['game.trialCount']+1};
      await play(2);
      await play(1,{west:true});
      await check('slalomReview',{...done,review:1,reviewCamera:3,reviewTicks:0});
      await play(1,{right:true,up:true});
      await check('inspectGate',{...done,review:1,reviewTicks:180,reviewHidden:1,ghostOn:1});
      await play(1,{east:true});
      await play(2);
      await check('returnToGold',{...done,review:0,ghostOn:1});
      // Run the final gates from the result shortcut. This is a real
      // finish in practice. The saved ghost and run count must survive.
      await play(1,{down:true});
      await play(90);
      await check('practiseGates',{...done,drill:2,drillMark:2255,drillTicks:2255});
      // Reuse the steering trace without the filming camera changes.
      await rideTo(h,i=>chase[i],2255,2495);
      await check('practiseFinish',{...done,drill:3,drillPhase:2,drillTicks:2495,
        drillMissed:0,ghostOn:1,hasGhost:1,trialBest:2483});
      await play(1,{east:true});
      await play(1);
      await check('practiseReplay',{...done,drill:0,review:1,reviewTicks:2255,reviewPaused:1});
      await play(1,{east:true});
      await play(2);
      await check('keepGold',{...done,drill:0,review:0,ghostOn:1,hasGhost:1,trialBest:2483});
    }
    // The translucent rider is strictly cosmetic. The original Open
    // rider, camera and traffic must be restored on returning to Open.
    await play(3,{east:true});
    await play(3,{right:true});
    await play(4);
    await play(3,{right:true});
    await play(3);
    await play(1,{south:true});
    await play(42,{south:true});
    await check('backToOpen',{mode:0,phase:1,ticks:42,ghostShown:0,hasGhost:1},true);
  } finally {
    await h?.close();
    if(existsSync(path)) unlinkSync(path);
    rmdirSync(scratch);
  }
}
