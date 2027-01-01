// One scored run per mountain. A faster retry replaces the whole result
// so all four totals can be reconstructed from seven finish times.
static Standings series;
static int seriesPlace, roundBest;
static const char *numbers[FIELD] = {"27", "8", "14", "5"};
static const char *places[FIELD] = {"1ST", "2ND", "3RD", "4TH"};
static cw_color silk(int rider) {
  static const unsigned colours[FIELD] = {0xf4faffff, 0xff6256ff, 0x48f3ecff, 0xffca39ff};
  return C(colours[rider]);
}
static void selectRoute(int k) {
  reset(&g, k, false);
  if (mode == CUP_MODE)
    startCup(&g);
}
static void nextMode(int dir) {
  static const int ring[4] = {RACE_MODE, FREERIDE_MODE, CUP_MODE, FLOW_MODE};
  for (int i = 0; i < 4; i++)
    if (mode == ring[i]) {
      mode = ring[(i + 4 + dir) % 4];
      break;
    }
  selectRoute(g.route);
}
static void refreshCup(void) {
  series = standings(records->cup);
  seriesPlace = 1;
  while (seriesPlace < FIELD && series.order[seriesPlace - 1] != 0)
    ++seriesPlace;
  roundBest = records->cup[g.route];
}
static int nextRound(void) {
  for (int i = 1; i <= ROUTES; i++) {
    int k = (g.route + i) % ROUTES;
    if (!records->cup[k])
      return k;
  }
  // Once the season is complete, offer the lowest-scoring stage.
  int worst = 0, next = (g.route + 1) % ROUTES;
  for (int i = 1; i < ROUTES; i++) {
    int k = (g.route + i) % ROUTES, place = cupPlace(k, records->cup[k]);
    if (place > worst) {
      worst = place;
      next = k;
    }
  }
  return next;
}
static void cupTable(float x, float y) {
  char text[70];
  box(x, y, 410, 276, INK);
  snprintf(text, sizeof text, "CUP     %d / %d", series.rounds, ROUTES);
  label(heavy, text, x, y - 105, 31, 2, C(0xffb679ff));
  for (int row = 0; row < FIELD; row++) {
    int id = series.order[row];
    float v = y - 45 + 46 * row;
    if (!id)
      box(x, v, 390, 42, C(0x41668191));
    box(x - 163, v, 7, 30, silk(id));
    snprintf(text, sizeof text, "#%s%s", numbers[id], id ? "" : "   YOU");
    label(heavy, text, x - 58, v, 27, 1, silk(id));
    snprintf(text, sizeof text, "%d PTS", series.points[id]);
    label(heavy, text, x + 108, v, 27, 1, CW_WHITE);
  }
}
static void cupSelect(void) {
  char text[80];
  box(367, 685, 628, 194, INK);
  label(heavy, "FOUR RIDERS   /   SEVEN DESCENTS", 367, 620, 29, 1, C(0xffbd70ff));
  prompt("Hold  {down}  to draft     /     Auto jump", 367, 646, 28);
  if (roundBest)
    snprintf(text, sizeof text, "%s    %.2f s    /    %d PTS", places[cupPlace(g.route, roundBest) - 1],
             roundBest / 60.f, cupPoints(cupPlace(g.route, roundBest)));
  else
    snprintf(text, sizeof text, "FINISH    10   /   6   /   3   /   1  PTS");
  label(heavy, text, 367, 718, 26, 1, CW_WHITE);
  label(sans, "Your best time on each course counts", 367, 755, 24, 0, C(0xc7e5f4ff));
  cupTable(1660, 752);
}
static void cupHud(void) {
  char text[86];
  int target = 0;
  float least = 1e6f;
  for (int i = 0; i < OPPONENTS; i++) {
    float distance = g.place == 1 ? g.s - g.pack[i].s : g.pack[i].s - g.s;
    if (distance >= 0 && distance < least) {
      target = i;
      least = distance;
    }
  }
  box(1700, 99, 352, 108, INK);
  label(heavy, places[g.place - 1], 1598, 80, 42, 0, CW_WHITE);
  snprintf(text, sizeof text, "%.2f s", g.tick / 60.f);
  label(heavy, text, 1771, 79, 29, 1, CW_WHITE);
  float metres = fabsf(wheelDistance(g.s) - wheelDistance(g.pack[target].s));
  snprintf(text, sizeof text, "%s  #%s   %.1f m", g.place == 1 ? "LEAD" : "CHASE", numbers[target + 1],
           metres);
  label(heavy, text, 1700, 126, 25, 1, silk(target + 1));
  if (g.passNotice || g.draft > .09f || g.tuck > .35f) {
    box(1700, 202, 352, 75, INK);
    if (g.passNotice)
      snprintf(text, sizeof text, "DRAFT PASS   x%d", g.passes);
    else if (g.draft > .09f)
      snprintf(text, sizeof text, "DRAFT   #%s", numbers[g.wake]);
    else
      snprintf(text, sizeof text, "TUCK");
    label(heavy, text, 1700, 193, 26, 1, C(0x91ffdaff));
    box(1540 + 160 * g.draft, 222, 320 * g.draft + 1, 6, C(0x91ffdaff));
  }
}
static void cupResult(void) {
  char text[86];
  int k = g.route;
  bool complete = series.rounds == ROUTES;
  bool champion = complete && seriesPlace == 1 && !g.practice;
  box(960, 267, 940, 95, INK);
  if (g.practice)
    snprintf(text, sizeof text, "PRACTICE    /    NO POINTS");
  else if (champion)
    snprintf(text, sizeof text, "CUP CHAMPION    /    %d PTS", series.points[0]);
  else if (newBest)
    snprintf(text, sizeof text, "%s    /    %s    /    %d PTS", name[k], places[g.place - 1],
             cupPoints(g.place));
  else
    snprintf(text, sizeof text, "%s    /    BEST   %.2f s", name[k], roundBest / 60.f);
  label(heavy, text, 960, 265, 45, 0, champion ? C(0xffca39ff) : CW_WHITE);
  box(695, 474, 410, 276, INK);
  label(heavy, "FINISH", 695, 369, 31, 2, C(0xffb679ff));
  for (int row = 0; row < FIELD; row++) {
    int id = 0, t = g.tick;
    for (int j = 0; j < OPPONENTS; j++) {
      int other = cupFinish(k, j);
      if (cupPlace(k, other) - 1 + (other >= g.tick) == row) {
        id = j + 1;
        t = other;
        break;
      }
    }
    float v = 429 + 46 * row;
    if (!id)
      box(695, v, 390, 42, C(0x41668191));
    box(532, v, 7, 30, silk(id));
    snprintf(text, sizeof text, "#%s%s", numbers[id], id ? "" : "   YOU");
    label(heavy, text, 637, v, 27, 1, silk(id));
    snprintf(text, sizeof text, "%.2f s", t / 60.f);
    label(heavy, text, 803, v, 27, 1, CW_WHITE);
  }
  cupTable(1225, 474);
  box(960, 720, 940, 176, INK);
  snprintf(text, sizeof text, "NEXT    /    %s", name[nextRound()]);
  label(heavy, text, 960, 670, 32, 1, C(0x91ffdaff));
  prompt("{jump}  Next round       {pedal}  Retry       {back}  Routes", 960, 703, 32);
  prompt("Hold  {display}  for replay", 960, 758, 25);
}
