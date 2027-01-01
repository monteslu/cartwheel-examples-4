// A first run on the controller. Exercise the stick, the camera half way
// through a cut, two different mistakes and a successful Open hand-off.
import { mkdirSync } from 'node:fs';
import assert from 'node:assert/strict';
import { call, openCart, ROOT } from './lib/romdev.mjs';
import { runMovie } from './foreshore-trace.mjs';

const dir = ROOT + '/out/gate/foreshore';
mkdirSync(dir, { recursive: true });
const film = process.argv.includes('--film');
const hosts = process.argv.slice(2).filter((value)=>!value.startsWith('--'));
for(const gpu of hosts.length ? hosts : ['gl','webgpu']){
  const h = await openCart('foreshore', {gpu, tag:'foreshore-lesson'});
  const play = async (n, buttons = {}) => {
    await call('input', { op:'set', ports:[buttons] }, h.session);
    await h.step(n);
  };
  const check = async (label, expected = {}, capture = true) => {
    const s = await h.state();
    console.log(gpu,label,s['game.lesson'],s['game.instruction'],s['game.ticks'],
      s['game.stick'],s['game.camera'],s['cw.rumble']);
    if(capture) await h.shot(dir + '/' + label + '-' + gpu + '.png');
    for(const [key,value] of Object.entries(expected)){
      assert.equal(s['game.' + key],value,label + ' ' + key);
    }
    return s;
  };
  try {
    await play(15);
    if(film){
      const opening=[
        {frames:102},{frames:5,west:true},{frames:96},
        {frames:108,south:true},{frames:110},
        // A short nudge leaves the rider in the headlights. Wait for
        // the same approach, then carve all the way to the stripe.
        {frames:8,left:true},{frames:328},
        {frames:72,left:true},{frames:279},
        {frames:91,right:true,west:true,south:true},{frames:1,south:true},
        {frames:154},{frames:1,south:true},
      ];
      await runMovie(h,dir + '/learn-to-ride-' + gpu + '.mp4',opening,95);
      await check('racing',{phase:1,mode:0,lesson:0,camera:2,ticks:570,exits:1,points:1000},false);
      continue;
    }
    const title = await check('title',{phase:0,mode:0,lesson:0});
    await play(3,{axes:{lx:.29}});
    const partial = await check('axis',{mode:0},false);
    assert(partial['game.stick']>.09 && partial['game.stick']<.2);
    await play(10,{axes:{lx:.072}});
    await check('deadzone',{mode:0,stick:0},false);
    await play(5,{west:true});
    await check('learn',{phase:1,lesson:1,instruction:0,ticks:0});
    await play(8,{north:true});
    const moving = await check('sweep',{camera:1,transition:9,ticks:0});
    assert(moving['game.lowView']>.38 && moving['game.lowView']<.51);
    assert.deepEqual(moving['cw.rumble'].slice(1),[0,62,142,37]);
    await play(9);
    await check('low',{camera:1,transition:0,lowView:1},false);
    await play(19,{north:true});
    await check('lookout',{camera:2,highView:1});
    await play(2);
    await play(18,{north:true});
    await check('normal',{camera:0,lowView:0,highView:0},false);
    // A second tap before Trucks settles starts from the blended view.
    await play(1);
    await play(7,{north:true});
    await play(1);
    await play(1,{north:true});
    const redirect = await check('redirect',{camera:2,transition:16,ticks:0},false);
    assert(redirect['game.lowView'] > moving['game.lowView'] - .02);
    assert(redirect['game.lowView'] < moving['game.lowView']);
    assert(redirect['game.highView'] > 0 && redirect['game.highView'] < .02);
    await play(1);
    await play(17,{north:true});
    await check('home',{camera:0,lowView:0,highView:0,ticks:0},false);
    await play(108,{south:true});
    await check('drafted',{lesson:1,instruction:2,ticks:54});
    await play(64);
    await check('avoid',{lesson:2,instruction:0});
    await play(8,{left:true});
    await play(218);
    await check('again',{lesson:2,instruction:3,reason:5,retry:1});
    await play(92);
    await check('reset',{lesson:2,instruction:0,phase:1,ticks:896},false);
    await play(72,{left:true});
    await play(159);
    await check('past',{lesson:2,instruction:2});
    await play(62);
    await check('lesson',{lesson:3,instruction:0});
    await play(19,{right:true,west:true});
    await play(1,{south:true});
    await check('early',{lesson:3,instruction:3,reason:2,retry:2});
    await play(84);
    await play(38,{right:true,west:true,south:true});
    const cue = await check('window',{lesson:3,instruction:1,sliding:12});
    assert.deepEqual(cue['cw.rumble'].slice(1),[0,154,284,71]);
    await play(1,{south:true});
    const pass = await check('approved',{lesson:3,instruction:2,exits:1});
    assert.deepEqual(pass['cw.rumble'].slice(1),[0,153,373,106]);
    await play(62);
    const diploma = await check('ready',{lesson:3,instruction:4,phase:2});
    assert.equal(diploma['game.best'],title['game.best']);
    assert.equal(diploma['game.wins'],title['game.wins']);
    assert.deepEqual(diploma['cw.rumble'],pass['cw.rumble']);
    await play(1,{south:true});
    await check('handoff',{phase:1,ticks:0,mode:0,lesson:0,retry:0},false);
    await play(30,{south:true});
    await play(2,{start:true});
    const hold = await check('paused',{phase:1},false);
    await play(16,{right:true});
    await check('still',{ticks:hold['game.ticks']},false);
    await play(2,{start:true});
    await play(13);
    const resumed = await check('resumed',{phase:1},false);
    assert(resumed['game.ticks']>hold['game.ticks']);
    await play(4,{east:true});
    await play(4,{west:true});
    await play(4,{east:true});
    await check('exitCoach',{phase:0,lesson:0},false);
  } finally {
    await h.close();
  }
}
