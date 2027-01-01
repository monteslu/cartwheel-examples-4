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
