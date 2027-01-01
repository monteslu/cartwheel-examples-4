// Show the same width of road as the timing camera covers. The narrow
// white marker is the actual deck centre, including drift after a turn.
static void lineUp(const Race *run) {
  int next = run->trial.gate;
  if (next == GATES)
    return;
  Gate gate = gates[next];
  float offset = gate.x - run->x;
  bool clear = fabsf(offset) <= gate.clearance;
  int metres = (int)ceilf(gate.station - run->s);
  char cue[64];
  snprintf(cue, sizeof cue, "%s     %d m", clear ? "ON LINE" : offset > 0 ? "RIGHT" : "LEFT", metres);
  slash(774, 84, 358, 72, INK);
  label(heavy, cue, 960, 114, 31, 2, clear ? AQUA : CREAM);
  slash(809, 147, 302, 5, C(0xfff3da50));
  slash(960 + 35 * (gate.x - gate.clearance), 144, 70 * gate.clearance, 10, clear ? AQUA : ORANGE);
  slash(956 + 35 * run->x, 139, 8, 20, CW_WHITE);
}
static void showSplit(void) {
  if (!g.notice || g.event < THROUGH)
    return;
  int last = g.trial.gate - 1;
  bool wide = g.event == WIDE;
  const char *judge = wide ? "MISSED    +2.50 s" : g.event == CENTRE ? "CENTRE" : "CLEAR";
  char split[80];
  if (wide)
    snprintf(split, sizeof split, "%s", judge);
  else if (book->time)
    snprintf(split, sizeof split, "%s      PB  %+.2f s", judge, delta / 60.f);
  else
    snprintf(split, sizeof split, "%s      %.2f s", judge, g.trial.split[last] / 60.f);
  slash(637, 897, 633, 76, wide ? C(0x7c1b0ee1) : INK);
  label(heavy, split, 960, 934, 35, 1, wide ? CREAM : AQUA);
  pressure(g.notice / 75.f, 669, 974, 568, wide ? ORANGE : AQUA);
}
static void slalomResult(void) {
  const char *name[] = {"FINISHED", "BRONZE", "SILVER", "GOLD"};
  const char *next[] = {"Bronze in 58 s", "Silver in 49 s", "Gold in 43 s", ""};
  const cw_color medalColour[] = {CREAM, C(0xff9464ff), C(0xb9e7f3ff), C(0xffce5aff)};
  char line[114];
  fade(0, 0, 1334, 1080, C(0x080c19fa), C(0x080c1900), false);
  ribbon(86, 136, 284);
  textLeft(heavy, "SLALOM", 89, 199, 34, 5, AQUA);
  textLeft(heavy, name[award], 78, 291, 110, -2, medalColour[award]);
  snprintf(line, sizeof line, "%.2f s    /    %d of %d gates    /    %d centres", g.trial.clock / 60.f,
           GATES - g.trial.missed, GATES, g.trial.centres);
  textLeft(heavy, line, 89, 411, 42, 0, CW_WHITE);
  if (g.trial.missed)
    snprintf(line, sizeof line, "Ride   %.2f s     +     %.2f s in penalties", g.ticks / 60.f,
             g.trial.missed * MISSED_TICKS / 60.f);
  else
    snprintf(line, sizeof line, "No penalties    /    %d clean exits    /    %d km/h", g.exits,
             (int)(g.peak * 3.6f + .5f));
  textLeft(sans, line, 90, 486, 34, 0, CREAM);
  if (!oldBest)
    snprintf(line, sizeof line, "Your first slalom     /     %d pts", g.points);
  else if (g.trial.clock < oldBest)
    snprintf(line, sizeof line, "New best by %.2f s     /     %d pts", (oldBest - g.trial.clock) / 60.f,
             g.points);
  else
    snprintf(line, sizeof line, "Best   %.2f s    /    %+.2f s    /    %d pts", book->time / 60.f,
             (g.trial.clock - oldBest) / 60.f, g.points);
  textLeft(heavy, line, 91, 579, 34, 1, AQUA);
  if (ghost.ready && (!oldBest || g.trial.clock < oldBest))
    snprintf(line, sizeof line, "Ghost saved. Race your best line on the next run.");
  else if (award == GOLD)
    snprintf(line, sizeof line, "Compare your splits on the next run.");
  else
    snprintf(line, sizeof line, "%s", next[award]);
  textLeft(sans, line, 90, 652, 33, 0, CREAM);
  action("{tuck}   Retry       {slide}   Replay       {back}   Title", 91, 788, 37);
  action("{drill}   Practise the last 4 seconds", 91, 865, 33);
}
