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
// Zero fits the best finish. A rider can choose Copper (1) or an
// unlocked finish in the guide until a better one is earned.
static int chosenPaint[ROUTES][2];
enum { SOLAR = 7, VOLT = 8 };
static bool hasVolt(void) { return multiCount(records, g.direct) >= VOLT_GOAL; }
static bool hasSolar(void) { return g.route == CROWNLINE && gapCount(records, g.direct) == NOTCHES; }
static int fittedPaint(void) {
  int best = sweepRecord(records, &g);
  int id = chosenPaint[g.route][g.direct];
  if (id == 1)
    return 0;
  if (id >= 3 && id <= best)
    return id;
  if (id == SOLAR && hasSolar())
    return SOLAR;
  if (hasVolt())
    return VOLT;
  if (hasSolar())
    return SOLAR;
  return best >= 3 ? best : 0;
}
static void changeFrame(void) {
  int next = g.paint < 3 ? 3 : g.paint + 1;
  if (next > bestSweep) {
    if (g.paint < SOLAR && hasSolar())
      next = SOLAR;
    else if (g.paint < VOLT && hasVolt())
      next = VOLT;
    else
      next = 1;
  }
  chosenPaint[g.route][g.direct] = next;
  g.paint = fittedPaint();
}
static bool awardNotch(void) {
  bool locked = !hasSolar();
  newGap = storeNotch(records, &g);
  if (newGap) {
    bestGap = notchRecord(records, g.direct, g.gap.site - 1);
    if (locked && hasSolar())
      chosenPaint[g.route][g.direct] = 0;
  }
  return newGap;
}
static void selectRoute(int k) {
  reset(&g, k, false);
  g.copycat = mode == FLOW_MODE && copySelected;
  if (mode == TRAIL_MODE) {
    startTrail(&g);
    g.direct = directSelected;
    g.jersey = jerseyRank(records, g.route, g.direct);
    g.paint = fittedPaint();
  }
  bestBalance = manualRecord(records, &g);
  bestSlide = slideRecord(records, &g);
  bestEdge = edgeRecord(records, &g);
  bestTransfer = transferRecord(records, &g);
  bestSkim = skimRecord(records, &g);
  bestSweep = sweepRecord(records, &g);
  trailBest = trailRecord(records, &g);
  trailFastest = trailTime(records, &g);
  if (mode == CUP_MODE)
    startCup(&g);
  if (mode == SPRINT_MODE)
    startSprint(&g, selectedSprint);
}
static void nextMode(int dir) {
  static const int ring[RIDE_MODES] = {RACE_MODE,   FREERIDE_MODE, CUP_MODE,
                                       SPRINT_MODE, TRAIL_MODE,    FLOW_MODE};
  for (int i = 0; i < RIDE_MODES; i++)
    if (mode == ring[i]) {
      mode = ring[(i + RIDE_MODES + dir) % RIDE_MODES];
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
