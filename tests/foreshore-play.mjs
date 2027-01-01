import { mkdirSync } from 'node:fs';
import assert from 'node:assert/strict';
import { openCart, ROOT, call } from './lib/romdev.mjs';
import { race, controls, runMovie, rideTo } from './foreshore-trace.mjs';

const dir = ROOT + '/out/gate/foreshore';
mkdirSync(dir, { recursive: true });
const gallery = process.argv.includes('--gallery');
const traffic = process.argv.includes('--traffic');
const film = process.argv.includes('--film');
const stretch = process.argv.includes('--stretch');
const hosts = process.argv.slice(2).filter((name) => !name.startsWith('--'));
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
    console.log(gpu,name,s['game.phase'],s['game.ticks'],s['game.points'],s['game.camera'],s['game.marks'],s['game.grit']);
    assert.equal(s['game.phase'],expected,name);
    if(['tuck','coast','retry','cliff'].includes(name)){
      assert.equal(s['game.marks'],0,name + ' should have clean pavement');
      assert.equal(s['game.grit'],0,name + ' should have no loose chips');
    }
    if(['slide','grip','exit'].includes(name)){
      assert(s['game.marks']>2, name + ' should mark the pavement');
      assert(s['game.grit']>0, name + ' should shed urethane');
    }
    await h.shot(dir + '/' + name + '-' + gpu + '.png');
    return s;
  };
  try {
    await play(15);
    if (film) {
      const opening=[{frames:90},{frames:1,south:true}];
      await runMovie(h,dir + '/gull-point-' + gpu + '.mp4',opening,race.length,91);
      const final = await h.state();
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
      tick=await rideTo(h,controls,tick,to);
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
