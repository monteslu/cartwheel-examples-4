// Five gates, one gold line and an immediate restart on every section.
static cw_color awardInk(int rank) {
  const unsigned tint[] = {0xc4d9e9ff, 0xffaa79ff, 0xdbedffff, 0xffd16cff};
  return C(tint[rank]);
}
static void countSprints(void) {
  sprintTotal = 0;
  for (int k = 0; k < ROUTES; ++k)
    for (int j = 0; j < SPRINTS; ++j)
      sprintTotal += records->sprints[k][j] != 0;
}
static void sprintHud(void) {
  char line[64];
  box(1696, 111, 364, 133, INK);
  snprintf(line, sizeof line, "%.2f s", sprintClock / 60.f);
  railTitle(heavy, line, 1538, 83, 45, 0, CW_WHITE);
  snprintf(line, sizeof line, "GOLD   %.2f s", pacer.finish / 60.f);
  railTitle(heavy, line, 1539, 140, 27, 1, awardInk(3));
  snprintf(line, sizeof line, "%+.2f", deltaSeconds);
  label(heavy, line, 1804, 88, 31, 0, deltaSeconds > 0 ? APRICOT : AQUA);
  int missed = sprintClock - g.tick;
  snprintf(line, sizeof line, "%d / %d", g.gates, SPRINT_GATES);
  label(heavy, line, 1803, 139, 25, 1, missed ? APRICOT : AQUA);
  if (missed) {
    box(1749, 216, 258, 56, INK);
    snprintf(line, sizeof line, "PENALTY  +%.2f", missed / 60.f);
    label(heavy, line, 1749, 215, 24, 1, APRICOT);
  }
  int first = sprintStart(g.route, g.sprint) % 45;
  for (int i = 1; i <= SPRINT_GATES; i++)
    box(715 + 490 * (45 * i - first) / SPRINT_LENGTH, 60, 5, 23, CW_WHITE);
}
static void sprintResult(void) {
  char line[96];
  int k = g.route;
  snprintf(line, sizeof line, "%s    /    %s", name[k], sprintName[k][g.sprint - 1]);
  box(960, 499, 1000, 568, C(0x041321e8));
  railTitle(sans, line, 518, 279, 35, 1, MIST);
  snprintf(line, sizeof line, "%02d  /  %02d", sprintTotal, ROUTES * SPRINTS);
  railTitle(heavy, line, 1215, 279, 33, 1, AQUA);
  float time = sprintClock / 60.f;
  cw_color ink = g.practice ? CW_WHITE : awardInk(sprintRank);
  railTitle(heavy, g.practice ? "PRACTICE" : awardName[sprintRank], 513, 380, 83, -2, ink);
  snprintf(line, sizeof line, "%.2f s", time);
  railTitle(heavy, line, 1031, 380, 83, -2, CW_WHITE);
  cw_r2d_line(V(516, 456), V(1404, 456), 2, C(0x91abbd7a));
  snprintf(line, sizeof line, "%d / %d GATES", g.gates, SPRINT_GATES);
  railTitle(heavy, line, 518, 512, 33, 0, CW_WHITE);
  snprintf(line, sizeof line, "+%.2f s", (sprintClock - g.tick) / 60.f);
  railTitle(heavy, line, 801, 512, 33, 0, g.gates == SPRINT_GATES ? MIST : APRICOT);
  snprintf(line, sizeof line, "GOLD    %.2f s", pacer.finish / 60.f);
  railTitle(heavy, line, 1074, 512, 33, 0, awardInk(3));
  if (g.practice)
    snprintf(line, sizeof line, "Practice runs leave your record unchanged");
  else if (newBest && oldBest)
    snprintf(line, sizeof line, "NEW BEST   /   %.2f s FASTER", (oldBest - sprintClock) / 60.f);
  else if (newBest)
    snprintf(line, sizeof line, "FIRST FINISH   /   TIME SAVED");
  else
    snprintf(line, sizeof line, "PERSONAL BEST    %.2f s", sprintBest / 60.f);
  label(heavy, line, 960, 603, 36, 1, AQUA);
  prompt("{pedal}  Retry     {jump}  Next sprint     {back}  Routes", 960, 681, 36);
  box(960, 854, 446, 72, INK);
  prompt("Hold {display}   Replay", 960, 838, 30);
}
