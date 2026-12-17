// Use the pad to cast on Landfall, including the early refusal at full mana.
import { mkdirSync } from 'node:fs';
import { openCart, ROOT } from './lib/romdev.mjs';
import assert from 'node:assert/strict';
const dir = ROOT + '/out/gate/groundswell';
mkdirSync(dir, { recursive: true });
for (const gpu of ['webgpu','gl']) {
  const h = await openCart('groundswell', { gpu, seed: 42, tag: 'gs-call' });
  const press = async button => {
    const f = h.frame + 2;
    await h.timeline([{frame:f,buttons:[button],until:f+3}],f+12);
  };
  try {
    await h.step(200);
    await press('south'); await h.step(65); await press('south'); await h.step(90); await press('south');
    await h.step(50);
    assert.deepEqual((await h.command('calls')).calls,[1,1]);
    await press('west');
    await press('left');
    const s = await h.state();
    console.log(gpu,s['ui.focus'],s['ui.item'],s['game.mana']);
    assert.equal(s['ui.item'],5);
    await h.shot(dir+'/call-'+gpu+'.png');
    await h.command('mana 1000');
    await press('south');
    assert.equal((await h.state())['ui.focus'],1);
    await h.command('clock 240');
    await h.command('mana 1000');
    await h.step(15);
    await h.shot(dir+'/ready-'+gpu+'.png');
    await press('south');
    assert.equal((await h.state())['ui.focus'],0);
    await press('south');
    const end = await h.state();
    console.log(gpu,end['game.mana'],end['game.phase']);
    assert.ok(end['game.mana'] >= 200 && end['game.mana'] < 250);
  } finally { await h.close(); }
}
