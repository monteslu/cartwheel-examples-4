// rainfield's rules with no engine and no GPU: builds the soak (games/rainfield/src/soak.c with the rules and the
// newcomer bot) with the system C compiler and holds the game to its promises, each with a control that must fail.
//   newcomer   the bot that reads only what the screen shows (bot.c) finishes level 1 on every one of 30 seeds
//              CONTROL: a player who drops every piece where it appears, never moving one, finishes level 1 on none
//   forgiving  a player who presses nothing at all is still playing 30 s in, on every seed
//   tremor     every time the ground settles it was telegraphed first (warned >= settled, both > 0 over the run)
//              CONTROL: the all-at-once tremor (--harsh-quake) settles with no warning
//   same       the same seed plays the same game twice (the hashes match)
//   balance    the newcomer and the competent bot (quicker hands) play levels 1 to 10 on 200 seeds each: level 1 loses
//              no game; no level loses more than 15% of the newcomer's games that reach it (10% of the competent's), and
//              no level loses more than 8 points more than the one before (no spike); the competent bot is never more
//              than 3 points worse at a level than the newcomer; every settling at every level was telegraphed for the
//              whole warning (6 s). The table goes to out/balance.md.
//              CONTROL: --spike 6 (level 6's rain six times as fast, clouds with no gap, four times the breakers) fails it
// Run: node tests/rainfield-rules.mjs [--no-balance]
import { spawn, spawnSync } from 'node:child_process';
import { mkdirSync, writeFileSync } from 'node:fs';
import { join, resolve, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';

const ROOT = resolve(dirname(fileURLToPath(import.meta.url)), '..');
const SRC = join(ROOT, 'games/rainfield/src');
const OUT = join(ROOT, 'build/rules');
mkdirSync(OUT, { recursive: true });
const exe = join(OUT, 'rainfield_soak');
const cc = spawnSync(process.env.CC || 'cc', ['-O2', '-std=c11', '-Wall', '-o', exe, join(SRC, 'soak.c'), join(SRC, 'sim.c'), join(SRC, 'bot.c'), '-lm'], { encoding: 'utf8' });
if (cc.status !== 0) { console.log(`FAIL build\n${cc.stderr}`); process.exit(1); }

const run = (...args) => {
  const r = spawnSync(exe, args, { encoding: 'utf8' });
  if (r.status !== 0) throw new Error(`soak ${args.join(' ')}: exit ${r.status}\n${r.stderr}`);
  const lines = r.stdout.trim().split('\n');
  const sum = Object.fromEntries(lines.at(-1).split(' ').slice(1).map((kv) => kv.split('=')).map(([k, v]) => [k, +v]));
  const games = lines.slice(0, -1).map((l) => Object.fromEntries(l.split(': ')[1].split(' ').map((kv) => kv.split('='))));
  return { sum, games };
};
let failed = 0;
const check = (name, ok, detail) => { console.log(`${ok ? 'ok  ' : 'FAIL'} ${name}: ${detail}`); if (!ok) failed++; };

const LV1 = 90 * 60;
const bot = run('30', String(LV1 + 300));
check('newcomer', bot.sum.reached_level2 === 30, `${bot.sum.reached_level2}/30 seeds finish level 1 (mean score ${bot.sum.mean_score})`);
const idle = run('30', String(LV1 + 300), '--idle');
check('newcomer control (never moves a piece)', idle.sum.reached_level2 === 0, `${idle.sum.reached_level2}/30 finish level 1 (must be 0)`);
const passive = run('30', String(30 * 60), '--passive');
const alive = passive.games.filter((g) => +g.ticks >= 30 * 60).length;
check('forgiving start', alive === 30, `${alive}/30 seeds still playing at 30 s with no input at all`);
const long = run('20', String(LV1 * 4));
check('tremor telegraphed', long.sum.settles > 0 && long.sum.warned >= long.sum.settles, `settled ${long.sum.settles}, warned ${long.sum.warned}`);
const harsh = run('20', String(LV1 * 4), '--harsh-quake');
check('tremor control (all at once)', harsh.sum.settles > 0 && harsh.sum.warned === 0, `settled ${harsh.sum.settles} with ${harsh.sum.warned} warnings (must be 0)`);
const again = run('30', String(LV1 + 300));
const same = again.games.every((g, i) => g.hash === bot.games[i].hash);
check('same seed, same game', same, same ? 'every hash matches' : 'hashes differ');

// ── balance: levels 1 to 10 ──
const runAsync = (...args) => new Promise((res, rej) => {
  const p = spawn(exe, args);
  let out = '';
  p.stdout.on('data', (d) => { out += d; });
  p.on('close', (code) => (code === 0 ? res(out) : rej(new Error(`soak ${args.join(' ')}: exit ${code}`))));
});
const WARN = 6 * 60, LV10 = 10 * LV1 + 300, SEEDS = 200;
// one soak per 50 seeds, all at once (the soak is one thread); --levels lines, seeds renumbered
async function levels(flags) {
  const parts = await Promise.all([0, 1, 2, 3].map((k) => runAsync(String(SEEDS / 4), String(LV10), '--levels', '--first', String(k * SEEDS / 4), ...flags)));
  return parts.join('').split('\n').filter((l) => l.startsWith('lv: ')).map((l) => Object.fromEntries(l.slice(4).split(' ').map((kv) => kv.split('=')).map(([k, v]) => [k, +v])));
}
function table(rows) {
  const out = [];
  for (let lv = 1; lv <= 10; lv++) {
    const r = rows.filter((x) => x.level === lv);
    if (!r.length) { out.push({ lv, n: 0, died: 0, rate: 0 }); continue; }
    const mean = (k) => r.reduce((a, x) => a + x[k], 0) / r.length;
    const settled = r.filter((x) => x.settles > 0);
    out.push({ lv, n: r.length, died: r.filter((x) => x.died).length, rate: 100 * r.filter((x) => x.died).length / r.length,
      spill: mean('spill_peak'), spillMax: Math.max(...r.map((x) => x.spill_peak)), leaked: mean('leaked'), rained: mean('rained'), poured: mean('poured'),
      boiled: mean('boiled'), pieces: mean('pieces'), calms: mean('calms'), settles: mean('settles'),
      warnMin: settled.length ? Math.min(...settled.map((x) => x.warn_min)) : null });
  }
  return out;
}
function ramp(t, cap) {
  const bad = [];
  if (t[0].died) bad.push(`level 1 lost ${t[0].died}`);
  for (const x of t) if (x.rate > cap) bad.push(`level ${x.lv} lost ${x.rate.toFixed(1)}%`);
  for (let i = 1; i < t.length; i++) if (t[i].rate - t[i - 1].rate > 8) bad.push(`level ${t[i].lv} jumps ${(t[i].rate - t[i - 1].rate).toFixed(1)} points`);
  return bad;
}
const pct = (t) => t.map((x) => x.rate.toFixed(0)).join(' ');
if (!process.argv.includes('--no-balance')) {
  const [nRows, cRows, sRows] = await Promise.all([levels([]), levels(['--competent']), levels(['--spike', '6'])]);
  const nT = table(nRows), cT = table(cRows), sT = table(sRows);
  const nBad = ramp(nT, 15), cBad = ramp(cT, 10);
  check('balance newcomer', !nBad.length, `deaths by level % ${pct(nT)}${nBad.length ? ': ' + nBad.join(', ') : ''}`);
  check('balance competent', !cBad.length, `deaths by level % ${pct(cT)}${cBad.length ? ': ' + cBad.join(', ') : ''}`);
  const worse = cT.filter((x, i) => x.n && x.rate > nT[i].rate + 3).map((x) => x.lv);
  check('competent never worse', !worse.length, worse.length ? `worse at level ${worse.join(', ')}` : 'at no level more than 3 points worse than the newcomer');
  const short = [...nT, ...cT].filter((x) => x.warnMin !== null && x.warnMin < WARN);
  check('tremors telegraphed at every level', !short.length && nT.some((x) => x.warnMin !== null),
    short.length ? `warned only ${Math.min(...short.map((x) => x.warnMin))} ticks at level ${short[0].lv}` : `every settling warned ${WARN / 60} s ahead (levels 2 to 10)`);
  const sBad = ramp(sT, 15);
  check('balance control (a spike at level 6)', sBad.length > 0, `deaths by level % ${pct(sT)}: ${sBad.join(', ') || 'passed (must fail)'}`);
  const md = ['# rainfield balance', '', `The rules soak (tests/rainfield-rules.mjs), ${SEEDS} seeds a bot, levels 1 to 10 (level 10 runs its 90 s and 5 s more).`,
    'A row is the games that reached the level: how many it lost, the spill (of 40) at its peak, and what the level poured, rained, leaked and boiled.', ''];
  for (const [name, t] of [['Newcomer (bot.c, a press every 8 ticks)', nT], ['Competent (a press every 4 ticks)', cT], ['Control: a spike at level 6 (must fail)', sT]]) {
    md.push(`## ${name}`, '', '| level | reached | lost | lost % | spill peak (mean / max) | rained | poured | leaked | boiled | pieces | calms | settles | least warning (ticks) |', '|---|---|---|---|---|---|---|---|---|---|---|---|---|');
    for (const x of t) if (x.n) md.push(`| ${x.lv} | ${x.n} | ${x.died} | ${x.rate.toFixed(1)} | ${x.spill.toFixed(1)} / ${x.spillMax.toFixed(1)} | ${x.rained.toFixed(1)} | ${x.poured.toFixed(1)} | ${x.leaked.toFixed(1)} | ${x.boiled.toFixed(1)} | ${x.pieces.toFixed(1)} | ${x.calms.toFixed(2)} | ${x.settles.toFixed(2)} | ${x.warnMin ?? '-'} |`);
    md.push('');
  }
  mkdirSync(join(ROOT, 'out'), { recursive: true });
  writeFileSync(join(ROOT, 'out/balance.md'), md.join('\n'));
  console.log(`     table: ${join(ROOT, 'out/balance.md')}`);
}
process.exit(failed ? 1 : 0);
