import { mkdirSync, readFileSync } from 'node:fs';
import assert from 'node:assert/strict';
import { openCart, ROOT, call } from './lib/romdev.mjs';

const dir = ROOT + '/out/gate/foreshore';
mkdirSync(dir, { recursive: true });
const gallery = process.argv.includes('--gallery');
const traffic = process.argv.includes('--traffic');
const film = process.argv.includes('--film');
const stretch = process.argv.includes('--stretch');
const hosts = process.argv.slice(2).filter((name) => !name.startsWith('--'));
const race = readFileSync(ROOT + '/tests/foreshore.inputs', 'utf8').trim().split('\n').map((row) => {
  const [direction, slide] = row.split(' ').map(Number);
  const buttons = { south: true };
  if (direction) buttons[direction < 0 ? 'left' : 'right'] = true;
  if (slide) buttons.west = true;
  return buttons;
});
const cameras = new Set([55, 86, 124, 180, 218, 272, 312, 348, 394]);
const controls = (i) => cameras.has(i) ? { ...race[i], north:true } : race[i];
const verify = (s) => {
  assert.equal(s['game.phase'], 2, 'Open race must finish first');
  assert.equal(s['game.ticks'], 2714);
  assert.equal(s['game.best'], 2714);
  assert.equal(s['game.camera'], 0);
  assert.equal(s['game.exits'], 4, 'slide releases');
  assert.equal(s['game.close'], 4, 'close passes');
  assert.equal(s['game.streak'], 6, 'longest chain');
  assert.equal(s['game.points'], 4850);
  assert(Math.abs(s['game.distance'] - s['game.rival'] - 3.72)<.04);
};

for (const gpu of hosts.length ? hosts : ['webgpu', 'gl']) {
  const h = await openCart('foreshore', { gpu, seed: 12, tag: 'foreshore-gull-point' });
  const play = async (frames, buttons = {}) => {
    await call('input', { op:'set', ports:[buttons] }, h.session);
    await h.step(frames);
  };
  const tap = async (button) => {
    await play(2, { [button]:true });
    await play(3);
  };
  const shot = async (name, expected = 1) => {
    const s = await h.state();
    console.log(gpu,name,s['game.phase'],s['game.ticks'],s['game.points'],s['game.camera']);
    assert.equal(s['game.phase'],expected,name);
    await h.shot(dir + '/' + name + '-' + gpu + '.png');
    return s;
  };
  try {
    await play(15);
    if (film) {
      const steps = [
        { frames:90, input:{ ports:[{}] } },
        { frames:1, input:{ ports:[{south:true}] } },
        ...race.map((_,i)=>({ frames:6,input:{ports:[controls(i)]} })),
        { frames:91,input:{ ports:[{}] } },
      ];
      const frames = steps.reduce((total,step)=>total+step.frames,0);
      const clip = await call('frame',{
        op:'video',frames,steps,path:dir+'/gull-point-'+gpu+'.mp4',
        video:{crf:17,preset:'veryfast',audioKbps:224},
      },h.session,{timeoutMs:840000});
      const final = await h.state();
      console.log('film',frames,clip.fileSha256,clip.audio?.peak,final['game.ticks'],final['game.points']);
      verify(final);
      continue;
    }
    if (!traffic) {
      await shot('title',0);
      await play(38, { south:true });
      await shot('tuck');
      await play(35);
      await shot('coast');
      await play(15, { west:true,right:true });
      await shot('slide');
      await play(111, { right:true });
      await shot('crash',4);
      await play(10, { south:true });
      const fresh = await shot('retry');
      assert.equal(fresh['game.ticks'],9);
      assert.equal(fresh['game.points'],0);
      await tap('east');
      if(!gallery){
        // Check Pro selection, then take a direct line into the first car in Open.
        await tap('right');
        assert.equal((await h.state())['game.mode'],1);
        await tap('left');
        await play(1,{south:true});
        await play(55,{south:true,left:true});
        await play(290,{south:true});
        await shot('impact',5);
        await tap('east');
        await tap('left');
        await play(1,{south:true});
        await play(184,{right:true,south:true});
        const cruise=await shot('cruise');
        assert.equal(cruise['game.mode'],2);
        assert(cruise['game.x']>3.2);
        await tap('east');
        await tap('right');
      }
    }
    await play(1, { south:true });
    const route = [
      ['draft',16], ['pass',45], ['close',49],
      ['trucks',63], ['grip',80], ['exit',82], ['cliff',104],
      ['seaside',110], ['overtake',132], ['release',137],
      ['bend',168], ['sprint',278], ['harbour',419],
      ['line',438], ['finish',race.length],
    ];
    if(stretch)route.push(['coasting',37],['push',3],['pull',112],['left',143],['road',180],
      ['lamp',231],['islet',349],['light',395],['cross',425],['checker',449]);
    // Front, side and clear views of the first car. The longer trace
    // also checks all seven crossings, including three wider passes.
    const approach = [
      ['headon',286], ['nose',291], ['grille',293], ['close',294],
      ['driver',296], ['side',298], ['clear',300], ['mirror',304],
    ];
    const crossings = [
      ['estate',663], ['pass2',669,2], ['hatch',1012], ['pass3',1018,2],
      ['saloon',1395], ['pass4',1401,3], ['bronze',1768], ['pass5',1774,4],
      ['blue',2182], ['pass6',2188,4], ['steel',2644], ['pass7',2650,4],
      ['finish',race.length*6],
    ];
    if (stretch) approach.push(...crossings);
    const targets = traffic ? approach : [
      ...route.map(([name,i])=>[name,i*6]), ['hatch',1012],
    ].sort((a,b)=>a[1]-b[1]);
    let tick=0;
    for(const [name,to,passes] of targets){
      if(gallery && to>137*6)break;
      // romdev input windows are absolute and the end is exclusive.
      // A screenshot takes no tick. Extra gallery views cannot change the run.
      let frame=h.frame;
      const entries=[];
      while(tick<to){
        const n=Math.min(to-tick,6-tick%6);
        const action=controls(Math.floor(tick/6));
        entries.push({frame,until:frame+n,buttons:Object.keys(action)});
        tick+=n;
        frame+=n;
      }
      await h.timeline(entries,frame);
      const s=await shot(name,name==='finish'?2:1);
      if(name==='finish')verify(s);
      else assert.equal(s['game.ticks'],to);
      if(passes!==undefined) assert.equal(s['game.close'],passes,name);
      if(name==='trucks')assert.equal(s['game.camera'],1);
      if(name==='cliff')assert.equal(s['game.camera'],2);
      if(name==='grip')assert.equal(s['game.sliding'],12);
      if(name==='exit')assert.equal(s['game.exits'],1);
      if(name==='close') {
        assert.equal(s['game.close'],0);
        assert(s['game.wake']>.21 && s['game.points']===100);
      }
      if(name==='clear' || name==='mirror') {
        assert.equal(s['game.close'],1);
        assert.equal(s['game.points'],550);
      }
    }
  } finally {
    await h.close();
  }
}
