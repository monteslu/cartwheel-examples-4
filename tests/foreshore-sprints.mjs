import assert from 'node:assert/strict';
import { mkdirSync, readFileSync } from 'node:fs';
import { call, openCart, ROOT } from './lib/romdev.mjs';
import { rideTo, runMovie } from './foreshore-trace.mjs';

const dir = ROOT + '/out/gate/foreshore';
mkdirSync(dir, { recursive: true });
const hosts = process.argv.slice(2).filter((arg) => !arg.startsWith('--'));
const film = process.argv.includes('--film');
// Six-tick digital windows from foreshore-rules.sh sprints. Each digit
// encodes left, neutral or right and a separate slide bit. Keep tuck held.
const routes = readFileSync(ROOT + '/tests/foreshore-sprints.inputs', 'utf8')
  .trim()
  .split('\n')
  .map((row) => {
    const [mode, sector, launch, finish, phase, margin, keys] = row.trim().split(' ');
    const controls = (i) => {
      const press = Number(keys[i]);
      const buttons = { south: true };
      if (press >= 3) buttons.west = true;
      if (press % 3 !== 1) buttons[press % 3 === 0 ? 'left' : 'right'] = true;
      if ([14, 32, 48].includes(i)) buttons.north = true;
      return buttons;
    };
    const ticks = Number(finish) - Number(launch);
    assert.equal(keys.length, Math.ceil(ticks / 6));
    return {
      controls,
      ticks,
      mode: +mode,
      sector: +sector,
      finish: +finish,
      launch: +launch,
      phase: +phase,
      margin: +margin,
    };
  });
const route = (mode, sector, phase = 2) =>
  routes.find((run) => run.mode === mode && run.sector === sector && run.phase === phase);
const bestOfThree = [route(0, 0), route(0, 3, 3), route(0, 5)];
function filmInput() {
  const steps = [{ frames: 73 }];
  for (const [i, heat] of bestOfThree.entries()) {
    steps.push(i ? { frames: 1, south: true } : { frames: 1, up: true }, { frames: 90 });
    for (let k = 0; k < heat.ticks; k += 6)
      steps.push({ frames: Math.min(6, heat.ticks - k), ...heat.controls(k / 6) });
    steps.push({ frames: i === 2 ? 104 : 72 });
  }
  steps.push({ frames: 1, west: true }, { frames: 328 }, { frames: 1, east: true }, { frames: 64 });
  return steps;
}
for (const gpu of hosts.length ? hosts : ['gl', 'webgpu']) {
  const h = await openCart('foreshore', { gpu, seed: 12, tag: 'foreshore-sprints' });
  const play = async (frames, buttons = {}) => {
    await call('input', { op: 'set', ports: [buttons] }, h.session);
    await h.step(frames);
  };
  const shot = (name) => h.shot(dir + '/' + name + '-' + gpu + '.png');
  const check = async (name, expected = {}) => {
    const s = await h.state();
    console.log(
      gpu,
      name,
      s['game.heat'],
      s['game.sector'],
      s['game.phase'],
      s['game.ticks'],
      s['game.margin'].toFixed(3),
    );
    for (const [k, v] of Object.entries(expected)) assert.equal(s['game.' + k], v, name + ' ' + k);
    return s;
  };
  try {
    await play(15);
    const initial = (await h.state())['game.best'];
    const won = {
      card: 0,
      heat: 3,
      redWins: 2,
      blueWins: 1,
      sector: 5,
      phase: 2,
      ticks: 2690,
      best: initial,
    };
    if (film) {
      await runMovie(h, dir + '/sprint-match-' + gpu + '.mp4', filmInput(), 0);
      await check('match movie', { ...won, finishCam: 0 });
      continue;
    }
    for (const [i, heat] of bestOfThree.entries()) {
      await play(1, i ? { south: true } : { up: true });
      const start = await check('line up', { card: 0, sector: heat.sector, roll: 90, phase: 1, heat: i + 1 });
      await play(48, { left: true, west: true });
      await check('lead-in', { roll: 42, ticks: start['game.ticks'] + 48 });
      await shot('rolling' + i);
      await play(42);
      await check('signal', { launch: heat.launch, ticks: heat.launch, points: 0, roll: 0 });
      let tick = 0;
      for (const age of [8, 145, heat.ticks - 51, heat.ticks - 10, heat.ticks]) {
        tick = await rideTo(h, heat.controls, tick, age);
        await shot('heat' + i + 'at' + tick);
      }
      const s = await check('beam', {
        ticks: heat.finish,
        phase: heat.phase,
        redWins: i === 2 ? 2 : 1,
        blueWins: +(i > 0),
        best: initial,
      });
      assert(Math.abs(s['game.margin'] - heat.margin) < 0.004);
      await play(54);
      await shot('result' + i);
    }
    await check('decision', won);
    await play(1, { west: true });
    const watch = await check('photo', {
      finishCam: 1,
      finishCamera: 3,
      finishPaused: 0,
      finishTick: 2690 - 149,
    });
    assert.equal(watch['game.finishFrame'], watch['game.finishTotal'] - 150);
    await play(70);
    await check('half speed', { finishTick: 2690 - 114 });
    await shot('finishWatch');
    await play(1, { south: true });
    await play(12);
    await check('paused', { finishPaused: 1, finishTick: 2690 - 114 });
    await play(10, { left: true });
    await check('back', { finishTick: 2690 - 124 });
    await play(2, { right: true, north: true });
    await check('frame forward', { finishCamera: 0, finishTick: 2690 - 122 });
    await play(1);
    for (let n = 1; n < 4; n++) {
      await play(1, { north: true });
      await play(2);
    }
    await play(1, { south: true });
    await play(212);
    await check('finish bend', { finishTick: 2690 - 16, finishCamera: 3 });
    await play(1, { up: true });
    await shot('lastMove');
    await play(40);
    await check('freeze', { ...won, finishPaused: 1, finishTick: 2690 });
    await shot('together');
    await play(1, { up: true });
    await shot('photo');
    await play(1, { south: true });
    await check('again', { finishTick: 2690 - 149, finishPaused: 0 });
    await play(1, { east: true });
    await check('results', { ...won, finishCam: 0 });
    await play(1, { up: true });
    await check('rematch', { card: 0, sector: 0, phase: 1, heat: 1, redWins: 0, blueWins: 0 });
    await play(1, { east: true });
    await play(1, { up: true });
    await check('fresh match', { card: 1, sector: 2, roll: 90 });
    for (let n = 0; n < 2; n++) {
      if (n) await play(1, { south: true });
      await play(90);
      await play(200, { right: true });
      await check('run wide', { card: 1, phase: 4, blueWins: n + 1, redWins: 0, best: initial });
      if (!n) {
        await play(1, { west: true });
        await play(315);
        await check('short replay', { finishCam: 1, finishPaused: 1, phase: 4 });
        await play(1, { east: true });
      }
    }
    await shot('straightSets');
    await play(1, { south: true });
    await check('new pair', { card: 2, sector: 5, roll: 90, heat: 1, blueWins: 0 });
    await play(1, { east: true });
    await play(1, { right: true });
    await play(1, { up: true });
    const pro = route(1, 5);
    await play(90);
    await check('expert signal', { mode: 1, card: 2, sector: 5, roll: 0, ticks: pro.launch });
    await rideTo(h, pro.controls, 0, pro.ticks);
    await check('expert', { mode: 1, ticks: pro.finish, phase: 2, redWins: 1 });
    await play(1, { east: true });
    await play(1, { left: true });
    await play(1, { south: true });
    await check('open', { heat: 0, mode: 0, phase: 1, ticks: 0, best: initial });
  } finally {
    await h.close();
  }
}
