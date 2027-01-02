static const char *duelNames[RACE_COURSES] = {"RIVER RUN", "HIGH WIRE", "AFTER RAIN", "OPEN RIDGE", "SUN BOWL", "ENDURO"};
// The three finish cameras frame the rider on the left. Use the same
// typography and control glyphs here as on the starting line.
static void resultTitle(const char *text, float y, float size, cw_color paint) {
  cw_text_style style = {.size = size, .letter_spacing = -size * .026f};
  float fit = fminf(1, 643 / cw_font_measure(heavy, text, &style).width);
  railTitle(heavy, text, 1187, y, size * fit, fit * style.letter_spacing, paint);
}
static void resultLine(float y) { cw_r2d_line(V(1193, y), V(1838, y), 1.7f, C(0x90b5cb62)); }
static void resultValue(const char *key, const char *value, float x, float y, cw_color paint) {
  railTitle(sans, key, x, y, 26, 2, MIST);
  railTitle(heavy, value, x - 1, y + 49, 43, -.8f, paint);
}
static void resultNumber(const char *key, int value, float x, float y) {
  char count[24];
  snprintf(count, sizeof count, "%d", value);
  resultValue(key, count, x, y, CW_WHITE);
}
static void resultHeader(const char *outcome, cw_color ink) {
  skyBand(841, 1190, 0, 1080, C(0x06142300), C(0x071726ef));
  skyBand(1190, 1920, 0, 1080, C(0x071726ef), C(0x05111efe));
  wordmark(1196, 98);
  static const char *events[] = {"RACE", "FREERIDE", "FLOW", "CUP", "SPRINT", "TRAIL"};
  label(heavy,
        g.trap.id        ? "SPEED TRAP"
        : g.four.joker.active ? "JOKER"
        : g.four.active  ? "FOUR CROSS"
        : g.river.open   ? duelNames[duelID(&g)]
        : g.river.active ? (g.river.rain   ? "AFTER RAIN"
                            : g.river.wire ? "HIGH WIRE"
                                           : "RIVER RUN")
        : g.copycat      ? "COPYCAT"
                         : events[mode],
        1722, 99, 32, 3, APRICOT);
  resultLine(157);
  char subtitle[72];
  if (g.trap.id)
    snprintf(subtitle, sizeof subtitle, "%s    /    %s", speedTraps[g.trap.id - 1].name,
             g.direct ? "Direct" : "Assisted");
  else if (g.four.active)
    snprintf(subtitle, sizeof subtitle, "%s    /    %d m    /    %s",
             g.river.open == UPPER_RIDGE ? "Sun Bowl" : "Open Ridge", (int)roundf(duelLength()),
             g.direct ? "Direct" : "Assisted");
  else if (g.river.open && pursuit.leg)
    snprintf(subtitle, sizeof subtitle, "Pursuit    /    %d of 2    /    %s", pursuit.leg,
             g.direct ? "Direct" : "Assisted");
  else if (g.river.active && showdown.round)
    snprintf(subtitle, sizeof subtitle, "Showdown    /    %d of %d    /    %s", showdown.round, DUELS,
             g.direct ? "Direct" : "Assisted");
  else if (g.river.active)
    snprintf(subtitle, sizeof subtitle, "Crownline    /    %d m    /    %s", (int)roundf(duelLength()), g.direct ? "Direct" : "Assisted");
  else if (g.sprint)
    snprintf(subtitle, sizeof subtitle, "%s    /    %s", name[g.route], sprintName[g.route][g.sprint - 1]);
  else if (g.trail && g.gap.runs)
    snprintf(subtitle, sizeof subtitle, "%s    /    %d of %d cliff gaps", name[g.route], g.gap.runs, NOTCHES);
  else
    snprintf(subtitle, sizeof subtitle, "%s    /    %d m", name[g.route],
             (int)roundf(wheelDistance(length(g.route))));
  railTitle(sans, subtitle, 1195, 213, 34, .6f, MIST);
  resultTitle(outcome, 303, 96, ink);
}
static void resultActions(void) {
  resultLine(818);
  if (g.river.open && pursuit.leg) {
    const char *next = g.practice       ? "{pedal}  Retry leg"
                       : pursuit.leg == 1 ? "{pedal}  Next leg"
                                          : "{pedal}  Rematch";
    keyLine(next, 1194, 887, 35, AQUA);
    keyLine("{back}  Routes", 1580, 887, 35, CW_WHITE);
  } else if (g.river.active && showdown.round) {
    const char *next = g.practice                ? "{pedal}  Retry round"
                       : showdown.round == DUELS ? "{pedal}  Rematch"
                                                 : "{pedal}  Next race";
    keyLine(next, 1194, 887, 35, AQUA);
    keyLine("{back}  Routes", 1580, 887, 35, CW_WHITE);
  } else if (g.sprint || g.cup || g.river.active || g.trap.id) {
    const char *next = g.trap.id        ? "{jump}  Next drop"
                       : g.river.open   ? "{jump}  Grid"
                       : g.river.active ? "{jump}  Next race"
                       : g.sprint       ? "{jump}  Next sprint"
                                        : "{jump}  Next round";
    keyLine(next, 1194, 887, 34, CW_WHITE);
    keyLine("{pedal}  Retry", 1471, 887, 34, CW_WHITE);
    keyLine("{back}  Routes", 1668, 887, 34, CW_WHITE);
  } else {
    keyLine("{pedal}  Retry", 1194, 887, 37, CW_WHITE);
    keyLine("{back}  Routes", 1489, 887, 37, CW_WHITE);
  }
  keyLine(!finishShot && closeDuel() ? "{camera}  Photo     {display}  Stats     Hold {display}  Replay"
                                     : "{camera}  Angle     {display}  Stats     Hold {display}  Replay",
          1194, 974, 30, MIST);
}
static void sprintResult(void) {
  char text[88];
  resultHeader(g.practice ? "PRACTICE" : awardName[sprintRank], g.practice ? CW_WHITE : awardInk(sprintRank));
  snprintf(text, sizeof text, "%.2f s", sprintClock / 60.f);
  resultValue("TIME", text, 1194, 420, CW_WHITE);
  snprintf(text, sizeof text, "%.2f s", pacer.finish / 60.f);
  resultValue("GOLD", text, 1420, 420, awardInk(3));
  snprintf(text, sizeof text, "%+.2f s", (sprintClock - pacer.finish) / 60.f);
  resultValue("GAP", text, 1645, 420, sprintClock <= pacer.finish ? AQUA : APRICOT);
  resultLine(532);
  snprintf(text, sizeof text, "%d / %d", g.gates, SPRINT_GATES);
  resultValue("GATES", text, 1194, 586, CW_WHITE);
  snprintf(text, sizeof text, "+%.2f s", (sprintClock - g.tick) / 60.f);
  resultValue("PENALTY", text, 1420, 586, g.gates == SPRINT_GATES ? CW_WHITE : APRICOT);
  snprintf(text, sizeof text, "%02d / %02d", sprintTotal, ROUTES * SPRINTS);
  resultValue("SPRINTS", text, 1645, 586, CW_WHITE);
  if (g.practice)
    snprintf(text, sizeof text, "PRACTICE    /    NO RECORD");
  else if (newBest && oldBest)
    snprintf(text, sizeof text, "NEW BEST    /    %.2f s FASTER", (oldBest - sprintClock) / 60.f);
  else if (newBest)
    snprintf(text, sizeof text, "FIRST FINISH    /    TIME SAVED");
  else
    snprintf(text, sizeof text, "PERSONAL BEST    /    %.2f s", sprintBest / 60.f);
  railTitle(heavy, text, 1193, 749, 34, .7f, AQUA);
}
static void cupResult(void) {
  char text[88];
  int k = g.route;
  bool champion = series.rounds == ROUTES && seriesPlace == 1 && !g.practice;
  if (champion)
    snprintf(text, sizeof text, "CUP CHAMPION");
  else if (g.practice)
    snprintf(text, sizeof text, "PRACTICE");
  else
    snprintf(text, sizeof text, "%s    +%d PTS", places[g.place - 1], cupPoints(g.place));
  resultHeader(text, champion || g.place == 1 ? awardInk(3) : CW_WHITE);
  railTitle(sans, "FINISH", 1194, 413, 27, 2, MIST);
  snprintf(text, sizeof text, "CUP    %d / %d", series.rounds, ROUTES);
  railTitle(sans, text, 1545, 413, 27, 2, MIST);
  for (int row = 0; row < FIELD; ++row) {
    int id = 0, t = g.tick;
    for (int j = 0; j < OPPONENTS; ++j) {
      int other = cupFinish(k, j);
      if (cupPlace(k, other) - 1 + (other >= g.tick) == row) {
        id = j + 1;
        t = other;
        break;
      }
    }
    float y = 467 + 52 * row;
    for (int col = 0; col < 2; col++) {
      float x = 1194 + 351 * col;
      int rider = col ? series.order[row] : id;
      if (!rider)
        skyBand(x, x + 293, y - 24, y + 24, C(0x285266db), C(0x28526687));
      box(x + 3, y, 6, 32, silk(rider));
      snprintf(text, sizeof text, "#%s", numbers[rider]);
      railTitle(heavy, text, x + 23, y, 33, 0, silk(rider));
      if (col)
        snprintf(text, sizeof text, "%d PTS", series.points[rider]);
      else
        snprintf(text, sizeof text, "%.2f s", t / 60.f);
      railTitle(heavy, text, x + 130, y, 32, -.4f, CW_WHITE);
    }
  }
  if (g.practice)
    snprintf(text, sizeof text, "PRACTICE    /    NO POINTS");
  else if (newBest)
    snprintf(text, sizeof text, "#27   YOU    /    TIME SAVED");
  else
    snprintf(text, sizeof text, "#27   YOU    /    BEST    %.2f s", roundBest / 60.f);
  railTitle(heavy, text, 1193, 701, 29, .5f, CW_WHITE);
  snprintf(text, sizeof text, "NEXT    /    %s", name[nextRound()]);
  railTitle(heavy, text, 1193, 759, 34, .7f, AQUA);
}
static void copyFinish(void) {
  int goal = copyTotal(g.route);
  const char *title = g.doubles == goal ? "PERFECT RUN" : g.matches == goal ? "ALL MATCHED" : "RUN COMPLETE";
  resultHeader(title, g.doubles == goal ? awardInk(3) : CW_WHITE);
  char s[96];
  snprintf(s, sizeof s, "%d / %d", g.matches, goal);
  resultValue("MATCHES", s, 1194, 420, AQUA);
  resultNumber("STREAK", g.bestRun, 1420, 420);
  resultNumber("BONUS", g.doubles, 1645, 420);
  resultLine(532);
  resultNumber("SPINS", g.tricks, 1194, 586);
  resultNumber("WHIPS", g.whips, 1420, 586);
  resultNumber("FLIPS", g.flips, 1645, 586);
  snprintf(s, sizeof s, "%s   /   %d MATCHES    +%d", newBest ? "NEW BEST" : "BEST", copyBest, copyBonus);
  railTitle(heavy, g.practice ? "PRACTICE    /    NO RECORD" : s, 1193, 749, 32, .6f, AQUA);
}
static void trailResult(void) {
  char s[86];
  resultHeader(g.direct ? "DIRECT FINISH" : "TRAIL COMPLETE", CW_WHITE);
  snprintf(s, sizeof s, "SWEEP    %d / %d", g.sweep.best, SWEEP_MOVES);
  railTitle(heavy, s, 1193, 791, 23, .18f, g.sweep.best == SWEEP_MOVES ? C(0xffcf6aff) : AQUA);
  if (g.gap.runs && !g.practice && !g.duel.attempts && !g.manuals) {
    snprintf(s, sizeof s, hasSolar() ? "SOLAR FRAME    /    %d FLIPS" : "%d   FLIPS", g.flips);
    railTitle(heavy, s, 1403, 791, 23, .18f, APRICOT);
  }
  if (g.duel.attempts) {
    snprintf(s, sizeof s, "WINS    %d / %d", g.duel.wins, g.duel.attempts);
    railTitle(heavy, s, 1403, 791, 23, .18f, CW_WHITE);
  }
  if (g.manuals) {
    snprintf(s, sizeof s, "MANUAL   %.1f m", g.bestManual);
    railTitle(heavy, s, 1580, 791, 23, .18f, APRICOT);
  }
  snprintf(s, sizeof s, "%d:%05.2f", g.tick / 3600, g.tick % 3600 / 60.f);
  resultValue("TIME", s, 1194, 420, CW_WHITE);
  snprintf(s, sizeof s, "%d km/h", (int)roundf(3.6f * g.fastest));
  resultValue("PEAK", s, 1420, 420, CW_WHITE);
  resultNumber("PUMPS", g.pumps, 1645, 420);
  resultLine(532);
  resultNumber("JUMPS", g.jumps, 1194, 586);
  resultNumber("WHIPS", g.whips, 1420, 586);
  snprintf(s, sizeof s, "%.1f m", g.longestJump);
  resultValue("LONGEST", s, 1645, 586, CW_WHITE);
  snprintf(s, sizeof s, "STREAK    %d        %s    %d", g.longest, newStreak ? "NEW BEST" : "BEST",
           trailBest);
  railTitle(heavy, s, 1193, 695, g.drifts ? 24 : 30, .6f, APRICOT);
  if (g.drifts) {
    snprintf(s, sizeof s, "SLIDES    %.1f m", g.bestSkid);
    railTitle(heavy, s, 1572, 695, 24, .35f, AQUA);
  }
  int bestTime = trailFastest;
  snprintf(s, sizeof s, "%s    /    %d:%05.2f", newBest ? "NEW BEST" : "PERSONAL BEST", bestTime / 3600,
           bestTime % 3600 / 60.f);
  railTitle(heavy, g.practice ? "PRACTICE    /    NO RECORD" : s, 1193, 749, 32, .6f, AQUA);
}
static void rideResult(void) {
  int k = g.route;
  char text[96];
  const char *result = g.flow              ? "FLOW COMPLETE"
                       : g.phase == SECOND ? "RIVAL WINS"
                       : g.freeride        ? medal(k, g.points)
                                           : "FIRST PLACE";
  resultHeader(result, g.phase == FIRST ? !strcmp(result, "GOLD") ? awardInk(3) : CW_WHITE : APRICOT);
  snprintf(text, sizeof text, "%.2f s", g.tick / 60.f);
  resultValue("TIME", text, 1194, 420, CW_WHITE);
  snprintf(text, sizeof text, "%d / %d", g.flow ? g.centres : g.gates, length(k) / 45 - 1);
  resultValue(g.flow ? "PERFECT" : "GATES", text, 1420, 420, CW_WHITE);
  if (g.freeride)
    resultNumber("POINTS", g.points, 1645, 420);
  else
    resultNumber("JUMPS", g.cleared, 1645, 420);
  resultLine(532);
  if (g.flow) {
    resultNumber("STREAK", g.longest, 1194, 586);
    resultNumber("BEST", best[recordIndex(k, FLOW_MODE)], 1420, 586);
    resultNumber("GATES", g.gates, 1645, 586);
  } else if (g.freeride) {
    resultNumber("CARVES", g.carves, 1194, 578);
    resultNumber("DRIFTS", g.drifts, 1312, 578);
    resultNumber("SPINS", g.tricks, 1418, 578);
    resultNumber("FLIPS", g.flips, 1515, 578);
    resultNumber("WHIPS", g.whips, 1601, 578);
    resultNumber("MANUALS", g.manuals, 1710, 578);
  } else {
    float gap = fabsf(wheelDistance(g.s) - wheelDistance(g.rival));
    snprintf(text, sizeof text, "%.1f m", gap);
    resultValue(g.phase == FIRST ? "LEAD" : "BEHIND", text, 1194, 586, g.phase == FIRST ? AQUA : APRICOT);
    if (k == CROWNLINE) {
      snprintf(text, sizeof text, "%d / 6", g.outsideGates);
      resultValue("OUTSIDE", text, 1420, 586, CW_WHITE);
    } else
      resultNumber("SPINS", g.tricks, 1420, 586);
    resultNumber("WHIPS", g.whips, 1601, 586);
    resultNumber("FLIPS", g.flips, 1730, 586);
  }
  if (g.practice)
    snprintf(text, sizeof text, "PRACTICE    /    NO RECORD");
  else if (g.flow)
    snprintf(text, sizeof text, "%d GATES CENTRED IN A ROW", g.longest);
  else if (g.freeride)
    snprintf(text, sizeof text, "PERSONAL BEST    /    %d PTS", best[recordIndex(k, FREERIDE_MODE)]);
  else if (g.phase == SECOND)
    snprintf(text, sizeof text, "CHAIN GATES TO CATCH THE RIVAL");
  else if (newBest && oldBest)
    snprintf(text, sizeof text, "NEW BEST    /    %.2f s FASTER", (oldBest - g.tick) / 60.f);
  else if (newBest && ghostAvailable)
    snprintf(text, sizeof text, "NEW BEST    /    GHOST SAVED");
  else if (!personal.finish && ghostAvailable && oldBest == g.tick)
    snprintf(text, sizeof text, "MATCHED BEST    /    GHOST SAVED");
  else
    snprintf(text, sizeof text, "PERSONAL BEST    /    %.2f s", best[recordIndex(k, RACE_MODE)] / 60.f);
  railTitle(heavy, text, 1193, 749, 32, .6f, AQUA);
}
#include "riverhud.inc"
#include "traphud.inc"
static void resultPanel(void) {
  if (finishHidden)
    return;
  if (finishShot == PHOTO) {
    photoResult();
    return;
  }
  if (g.trap.id)
    trapResult();
  else if (g.river.active)
    riverResult();
  else if (g.trail)
    trailResult();
  else if (g.copycat)
    copyFinish();
  else if (g.sprint)
    sprintResult();
  else if (g.cup)
    cupResult();
  else
    rideResult();
  resultActions();
}
// The shot keeps the rider on the left, so the landing and the
// outside of the turn remain visible while choosing a way back.
static int fallMetres;
static void fallPanel(void) {
  resultHeader(g.missedGap ? "MISSED THE GAP" : "OFF THE RIDGE", CW_WHITE);
  char text[80];
  fallMetres = (int)roundf(fmaxf(0, wheelDistance(g.s) - firstMetre()));
  snprintf(text, sizeof text, "%d m", fallMetres);
  resultValue("DISTANCE", text, 1194, 417, CW_WHITE);
  snprintf(text, sizeof text, "%.2f s", g.tick / 60.f);
  resultValue("TIME", text, 1425, 417, CW_WHITE);
  if (g.trail)
    resultNumber("JUMPS", g.jumps, 1653, 417);
  else if (g.copycat) {
    snprintf(text, sizeof text, "%d / %d", g.matches, g.attempts);
    resultValue("MATCHES", text, 1653, 417, CW_WHITE);
  } else if (g.flow)
    resultNumber("PERFECT", g.centres, 1653, 417);
  else if (g.freeride)
    resultNumber("POINTS", g.points, 1653, 417);
  else
    resultNumber("GATES", g.gates, 1653, 417);
  resultLine(529);
  railTitle(heavy, "PRACTICE", 1194, 584, 32, 2, AQUA);
  if (approachTick >= 0) {
    keyLine(g.missedGap ? "{down}  Retry jump" : "{down}  Retry section", 1194, 650, 37, CW_WHITE);
    snprintf(text, sizeof text, "-%.2f s", (g.tick - approachTick) / 60.f);
    railTitle(heavy, text, 1652, 650, 35, 0, AQUA);
  }
  if (latest >= oldest)
    keyLine("{brake}  Rewind", 1194, 733, 34, CW_WHITE);
  if (checkpoint.tick)
    keyLine("{jump}  Checkpoint", 1489, 733, 34, CW_WHITE);
  resultLine(810);
  keyLine("{pedal}  Restart", 1194, 881, 37, CW_WHITE);
  keyLine("{back}  Routes", 1489, 881, 37, CW_WHITE);
  keyLine("{camera}  Angle     {display}  Stats     Hold {display}  Replay", 1194, 971, 30, MIST);
}
