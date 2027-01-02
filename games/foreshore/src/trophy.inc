// The Cup mark is drawn at the same resolution as the scoreboard.
// Shaded facets keep the handle and rim legible against the sunset.
static void badgeFace(float x, float y, float s, const float p[8], unsigned col) {
  cw_vec2 corners[4];
  for (int k = 0; k < 4; k++)
    corners[k] = V(x + p[k * 2] * s, y + p[k * 2 + 1] * s);
  cw_r2d_polygon(corners, 4, C(col));
}
static void trophy(float x, float y, float s) {
  for (int side = -1; side <= 1; side += 2) {
    float a = side;
    badgeFace(x, y, s, (float[]){a * 20, 8, a * 39, 8, a * 38, 13, a * 21, 13}, 0xe39b43ff);
    badgeFace(x, y, s, (float[]){a * 39, 8, a * 34, 10, a * 31, 25, a * 36, 26}, 0xfed682ff);
    badgeFace(x, y, s, (float[]){a * 36, 26, a * 31, 23, a * 11, 35, a * 10, 40}, 0xd68337ff);
    badgeFace(x, y, s, (float[]){a * 23, 0, 0, 0, 0, 42, a * 14, 34}, side > 0 ? 0xd8812fff : 0xffca5aff);
    badgeFace(x, y, s, (float[]){a * 9, 36, a * 14, 34, a * 21, 2, a * 14, 2},
              side < 0 ? 0xffeaa2ff : 0xb76322ff);
    badgeFace(x, y, s, (float[]){a * 8, 37, 0, 39, 0, 53, a * 4, 52}, side > 0 ? 0xbd6226ff : 0xffdd7aff);
  }
  badgeFace(x, y, s, (float[]){-26, 0, 26, 0, 25, 5, -25, 5}, 0xfff1b7ff);
  badgeFace(x, y, s, (float[]){-5, 51, 5, 51, 17, 57, -17, 57}, 0xffda78ff);
  badgeFace(x, y, s, (float[]){-18, 57, 18, 57, 18, 62, -18, 62}, 0xc67b26ff);
}
static void cupCallout(void) {
  bool resume = cupResume(&book->cup);
  slash(1400, 66, 427, 88, C(0x130e20d6));
  slash(1400, 66, 6, 88, C(0xffd569ff));
  trophy(1467, 84, .82f);
  action(resume ? "{look_back}   Resume Cup" : "{look_back}   Coast Cup", 1522, 88, 35);
}
static void cupStrip(void) {
  const Ticket *ticket = &cup.entry;
  const char *stage[3] = {(ticket->route & 1) ? "SLALOM" : "PACK", (ticket->route & 2) ? "SQUALL" : "OPEN",
                          "PURSUIT"};
  char labelText[44];
  for (int j = 0; j < 3; j++) {
    float x = 85 + j * 288;
    bool selected = j == ticket->round;
    bool done = j < ticket->round;
    cw_color colour = selected ? ORANGE : done ? AQUA : C(0xb9bbc785);
    slash(x, 131, 267, 5, colour);
    if (done)
      snprintf(labelText, sizeof labelText, "%s   +%d", stage[j], ticket->credit[j]);
    else if (selected || j == 2)
      snprintf(labelText, sizeof labelText, "%02d   %s", j + 1, stage[j]);
    else
      snprintf(labelText, sizeof labelText, "02   DUEL");
    textLeft(heavy, labelText, x, 171, 26, 1.5f, selected ? CW_WHITE : done ? AQUA : C(0xbbbbc3ff));
  }
}
static void showGrid(void) {
  int leg = cup.entry.round, mode = cupMode(&cup), points = cupPoints(&cup);
  char line[94];
  fade(0, 0, 1385, 1080, C(0x070e22fa), C(0x070e2200), false);
  fade(0, 731, 1920, 349, C(0x070e2200), C(0x070e22cb), true);
  trophy(106, 53, .745f);
  textLeft(heavy, "COAST CUP", 161, 79, 32, 4.2f, CREAM);
  cupStrip();
  textLeft(heavy, leg == 0 ? "QUALIFY" : leg == 1 ? "DUEL" : "THE PURSUIT", 76, 281, 94, -2.7f, CW_WHITE);
  if (leg < CUP_FINAL) {
    const char *a = leg ? "OPEN" : "PACK", *b = leg ? "SQUALL" : "SLALOM";
    bool hard = mode == SLALOM || mode == SQUALL;
    slash(85, 372, 305, 87, hard ? INK : ORANGE);
    slash(414, 372, 305, 87, hard ? ORANGE : INK);
    label(heavy, a, 249, 416, 41, 2, CW_WHITE);
    label(heavy, b, 578, 416, 41, 2, CW_WHITE);
    action("{left}   {right}   Choose event", 87, 491, 32);
    const char *description = mode == PACK     ? "Start fifth and chase four boards over 560 m."
                              : mode == SLALOM ? "Ride through 16 gates. A miss adds 2.5 s."
                              : mode == SQUALL ? "Use the worn lines in the rain to beat Blue."
                                               : "Race Blue to the harbour. Watch for cars.";
    const char *score = mode == PACK     ? "4 pts for first, then 3, 2, 1 or 0"
                        : mode == SLALOM ? "Gold +5   /   Silver +3   /   Bronze +2   /   Finish +1"
                        : mode == SQUALL ? "Win +5   /   Within 10 m +3   /   Finish +1"
                                         : "Win +4   /   Within 10 m +2   /   Finish +1";
    textLeft(sans, description, 88, 600, 33, 0, CREAM);
    textLeft(heavy, score, 88, 659, 34, .2f, AQUA);
    if (!leg)
      snprintf(line, sizeof line, "Earn 3 pts over two rounds to reach the final.");
    else if (points >= CUP_QUALIFY)
      snprintf(line, sizeof line, "%d pts. Qualified. Gain 60 cm per extra point.", points);
    else
      snprintf(line, sizeof line, "%d pt%s. Earn %d more to qualify.", points, points == 1 ? "" : "s",
               CUP_QUALIFY - points);
    textLeft(sans, line, 88, 752, 32, 0, CREAM);
  } else {
    int route = cup.entry.route;
    snprintf(line, sizeof line, "%d pts    /    %.1f m gained", points, points * .6f);
    textLeft(heavy, line, 87, 397, 49, 1, AQUA);
    textLeft(sans, "Catch Blue before the lighthouse to win the Cup.", 88, 480, 33, 0, CREAM);
    textLeft(sans, "Your points bring Blue closer at the start.", 88, 538, 33, 0, CREAM);
    if (book->cup.fastest[route]) {
      unsigned total = book->cup.titles[route];
      snprintf(line, sizeof line, "Best final   %.2f s    /    %u cup%s", book->cup.fastest[route] / 60.f,
               total, total == 1 ? "" : "s");
      textLeft(heavy, line, 88, 683, 37, .5f, CREAM);
    }
  }
  textLeft(heavy, cup.entry.retryUsed ? "RETRY USED" : "ONE RETRY FOR THE WHOLE CUP", 87, 855, 27, 2, CREAM);
  slash(83, 912, 356, 83, ORANGE);
  prompt(leg == CUP_FINAL ? "{tuck}   Chase" : "{tuck}   Race", 269, 929, 38);
  action(leg ? "{back}   Save and leave" : "{back}   Title", 509, 934, 33);
}
static void cupOutcome(void) {
  char line[100];
  int leg = cup.entry.round, mode = g.mode;
  bool last = leg == CUP_FINAL, qualified = canAdvance(&cup), again = canRetry(&cup);
  fade(0, 0, 1330, 1080, C(0x070e22fc), C(0x070e2200), false);
  trophy(106, 53, .745f);
  textLeft(heavy, "COAST CUP", 161, 79, 32, 4.2f, CREAM);
  cupStrip();
  const char *headline = last && g.phase == SHOULDER  ? "OFF ROAD"
                         : last && g.phase == TRAFFIC ? "COLLISION"
                         : last                       ? (cup.champion ? "CUP WON" : "BLUE WINS")
                         : !qualified && again        ? "TRY AGAIN"
                         : !qualified                 ? "ELIMINATED"
                         : leg                        ? "QUALIFIED"
                                                      : "ROUND ONE";
  textLeft(heavy, headline, 76, 286, 94, -2, CW_WHITE);
  if (last) {
    if (g.phase == TRAFFIC || g.phase == SHOULDER)
      snprintf(line, sizeof line, "%d m from the line", (int)ceilf(fmaxf(0, FINISH - g.s)));
    else
      marginText(line, sizeof line);
    char detail[132];
    snprintf(detail, sizeof detail, "%s    /    %.2f s", line, (g.ticks - match.launch) / 60.f);
    textLeft(heavy, detail, 87, 404, 44, 0, CREAM);
    if (cup.champion) {
      unsigned slot = cup.entry.route;
      unsigned total = book->cup.titles[slot];
      snprintf(line, sizeof line, "%s   %.2f s     /     %u cup%s", cup.newBest ? "New best" : "Best final",
               book->cup.fastest[slot] / 60.f, total, total == 1 ? "" : "s");
      textLeft(heavy, line, 88, 504, 36, .8f, AQUA);
    }
  } else {
    const char *unit = cup.earned == 1 ? "pt" : "pts";
    if (g.phase == TRAFFIC || g.phase == SHOULDER)
      snprintf(line, sizeof line, "%s     +0 pts", g.phase == TRAFFIC ? "Traffic collision" : "Off the road");
    else if (mode == PACK)
      snprintf(line, sizeof line, "%s of 5     +%d %s", placeName[g.pack.rank], cup.earned, unit);
    else if (mode == SLALOM)
      snprintf(line, sizeof line, "%.2f s    /    %d gates     +%d %s", g.trial.clock / 60.f,
               GATES - g.trial.missed, cup.earned, unit);
    else
      snprintf(line, sizeof line, "%s by %.1f m     +%d %s", g.phase == WON ? "Won" : "Beaten",
               fabsf(g.s - g.rival), cup.earned, unit);
    textLeft(heavy, line, 88, 399, 45, .4f, CREAM);
    snprintf(line, sizeof line, "%d cup point%s    /    %.1f m gained", cupPoints(&cup),
             cupPoints(&cup) == 1 ? "" : "s", .6f * cupPoints(&cup));
    textLeft(heavy, line, 88, 499, 38, .3f, AQUA);
    textLeft(sans,
             !qualified ? "You need 3 pts across both rounds."
             : leg      ? "Catch Blue in the final to win the Cup."
                        : "Every point brings Blue 60 cm closer in the final.",
             89, 597, 32, 0, CREAM);
  }
  if (again && qualified)
    action("{ghost}   Use your retry", 87, 713, 33);
  else if (cup.entry.retryUsed)
    textLeft(heavy, "RETRY USED", 88, 731, 27, 2, CREAM);
  slash(83, 811, 360, 84, ORANGE);
  prompt(qualified ? "{tuck}   Next round" : again ? "{tuck}   Use retry" : "{tuck}   New cup", 273, 830, 36);
  action("{slide}   Replay", 88, 951, 32);
  if (!last)
    action("{drill}   Practice", 402, 951, 32);
  action(qualified || again ? "{back}   Leave cup" : "{back}   Title", last ? 402 : 731, 951, 32);
}
static void cupLeave(void) {
  fade(0, 0, 1920, 1080, C(0x070e22b7), C(0x070e22b7), false);
  label(heavy, "LEAVE THE CUP?", 960, 429, 72, -1, CW_WHITE);
  label(sans, "This run and its points will be lost.", 960, 535, 38, 0, CREAM);
  slash(659, 620, 267, 76, ORANGE);
  prompt("{tuck}   Stay", 800, 637, 36);
  action("{back}   Leave", 1014, 638, 36);
}
