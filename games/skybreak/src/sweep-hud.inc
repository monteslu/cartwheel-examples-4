// A colour stays with the bike for the whole run, replay included.
// A new finish is fitted the next time the player takes that route.
static const char *frameName(int n) {
  return n == VOLT    ? "Volt"
         : n == SOLAR ? "Solar"
         : n == 6     ? "Aurora"
         : n == 5     ? "Jade"
         : n == 4     ? "Glacier"
         : n == 3     ? "Silver"
                      : "Copper";
}
static void sweepCard(void) {
  char text[64];
  int total = 0;
  for (int k = 0; k < ROUTES; k++) {
    Ride trial = {.route = k, .direct = g.direct};
    total += sweepRecord(records, &trial) == SWEEP_MOVES;
  }
  box(331, 625, 526, 112, C(0x061522e8));
  cw_color ink = bestSweep == SWEEP_MOVES ? C(0xffcf6aff) : AQUA;
  railTitle(heavy, "CLEAN SWEEP", 98, 603, 30, 1, CW_WHITE);
  snprintf(text, sizeof text, "%d / %d", bestSweep, SWEEP_MOVES);
  railTitle(heavy, text, 473, 603, 29, 1, ink);
  if (bestSweep >= 3 || hasSolar() || hasVolt())
    snprintf(text, sizeof text, "%s frame      %d of %d routes swept", frameName(g.paint), total, ROUTES);
  else
    snprintf(text, sizeof text, "Six moves in 30 s. Three earn silver.");
  railTitle(sans, text, 98, 646, 26, .15f, bestSweep >= 3 ? ink : MIST);
}
static void sweepHud(void) {
  const Sweep *s = &g.sweep;
  if (!s->count)
    return;
  static const char *names[SWEEP_MOVES] = {"Whip", "Pump", "Manual", "Bank", "Slide", "Pass"};
  int remaining = SWEEP_SPAN + 1, first = 0;
  char text[68];
  box(339, 969, 570, 126, INK);
  bool complete = s->count == SWEEP_MOVES;
  cw_color badge = complete ? C(0xffd166ff) : AQUA;
  snprintf(text, sizeof text, "CLEAN SWEEP    %d / %d", s->count, SWEEP_MOVES);
  railTitle(heavy, text, 77, 935, 26, .46f, complete ? badge : CW_WHITE);
  for (int i = 0; i < SWEEP_MOVES; i++) {
    int ticks = s->left[i];
    if (ticks && ticks < remaining) {
      first = i;
      remaining = ticks;
    }
    float x = 114 + 90 * i;
    label(heavy, names[i], x, 978, 23, .13f, ticks ? CW_WHITE : C(0xa7becdff));
    box(x, 1006, 76, 6, C(0x445c70ff));
    if (ticks) {
      float span = fmaxf(2, 76.f * ticks / SWEEP_SPAN);
      box(x - 38 + .5f * span, 1006, span, 6, ticks < 300 ? APRICOT : badge);
    }
  }
  if (!g.practice && s->award)
    snprintf(text, sizeof text, "%s frame won", frameName(s->best));
  else if (s->count == 5 && !s->left[SWEEP_PASS] && !g.duel.time && canChallenge(&g)) {
    prompt("{up}   Breakaway", 487, 919, 25);
    return;
  } else if (complete)
    snprintf(text, sizeof text, g.practice ? "Practice clear" : "All six in 30 s");
  else
    snprintf(text, sizeof text, "%s   %.1f s", names[first], remaining / 60.f);
  label(sans, text, 487, 935, 24, .12f, remaining < 300 && !complete && !s->award ? APRICOT : badge);
}
