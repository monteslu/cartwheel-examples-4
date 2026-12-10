// rainfield's rules with no engine and no GPU: builds the soak (games/rainfield/src/soak.c with the rules and the
// newcomer bot) with the system C compiler and holds the game to its promises, each with a control that must fail.
//   newcomer   the bot that reads only what the screen shows (bot.c) finishes level 1 on every one of 30 seeds
//              CONTROL: a player who drops every piece where it appears, never moving one, finishes level 1 on none
//   forgiving  a player who presses nothing at all is still playing 30 s in, on every seed
//   tremor     every time the ground settles it was telegraphed first (warned >= settled, both > 0 over the run)
//              CONTROL: the all-at-once tremor (--harsh-quake) settles with no warning
//   same       the same seed plays the same game twice (the hashes match)
// Run: node tests/rainfield-rules.mjs
import { spawnSync } from 'node:child_process';
import { mkdirSync } from 'node:fs';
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
process.exit(failed ? 1 : 0);
