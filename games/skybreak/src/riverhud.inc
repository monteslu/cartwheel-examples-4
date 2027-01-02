static void raceMargin(char *text, size_t size);
static const char *shellNames[] = {"COPPER", "SILVER", "GOLD", "ECLIPSE"};
static cw_color shellInk(int id) {
  static const unsigned tint[] = {0xff914fff, 0xd4e8ffff, 0xffd36cff, 0x69ffddff};
  return C(tint[id]);
}
// Reserve a row for each course, including unplayed rounds. The chip
// and time are the winner's. A rematch always starts on the same track.
static void showdownRows(float x, float y, float spacing) {
  for (int i = 0; i < DUELS; i++) {
    int value = showdown.time[i];
    bool next = !value && i + 1 == showdown.round;
    cw_color ink = value > 0 ? AQUA : value < 0 ? C(0xff806bff) : next ? CW_WHITE : MIST;
    char line[32];
    snprintf(line, sizeof line, "0%d", i + 1);
    railTitle(heavy, line, x, y, 27, .5f, next ? APRICOT : MIST);
    if (next)
      box(x + 48, y, 5, 28, ORANGE);
    railTitle(heavy, duelNames[showdownRace(&showdown, i + 1)], x + 65, y, 31, .3f, ink);
    if (value) {
      railTitle(heavy, value > 0 ? "YOU" : "RED", x + 296, y, 28, .7f, ink);
      snprintf(line, sizeof line, "%.3f s", abs(value) * .001);
      railTitle(sans, line, x + 392, y, 31, .35f, CW_WHITE);
    } else if (next)
      railTitle(heavy, "ON THE LINE", x + 296, y, 28, .6f, APRICOT);
    y += spacing;
  }
}
static void showdownGrid(void) {
  char text[80];
  box(1551, 287, 630, 436, C(0x051727ed));
  box(1551, 69, 630, 5, AQUA);
  railTitle(heavy, "SHOWDOWN", 1279, 122, 40, .5f, CW_WHITE);
  snprintf(text, sizeof text, "%d  /  %d", showdown.round, DUELS);
  label(heavy, text, 1759, 122, 34, .8f, AQUA);
  cw_r2d_line(V(1280, 163), V(1821, 163), 2, C(0x90b5cb62));
  showdownRows(1280, 206, 55);
  cw_r2d_line(V(1280, 356), V(1821, 356), 2, C(0x90b5cb62));
  int done = showdown.round - 1;
  if (done) {
    snprintf(text, sizeof text, "You  %d    /    Red  %d", showdown.wins, done - showdown.wins);
    railTitle(heavy, text, 1280, 403, 32, .5f, CW_WHITE);
    if (showdown.wins == done)
      snprintf(text, sizeof text, "%.3f s left for Eclipse", (ECLIPSE_MS - showdown.total) * .001);
    else
      snprintf(text, sizeof text, "%s",
               done == 1       ? "Win both remaining races for Silver"
               : showdown.wins ? "Winner takes the series"
                               : "Race for a course best");
  } else {
    railTitle(sans, "Two wins for Silver. Sweep for Gold.", 1280, 403, 30, .1f, CW_WHITE);
    snprintf(text, sizeof text, "Sweep in %.3f s for Eclipse", ECLIPSE_MS * .001);
  }
  railTitle(sans, text, 1280, 455, 30, .1f, AQUA);
}
static void showdownResult(void) {
  bool complete = showdown.round == DUELS && !g.practice;
  bool title = complete && showdown.wins >= 2;
  const char *message = g.practice         ? "PRACTICE"
                        : title            ? showdown.wins == DUELS ? "CLEAN SWEEP" : "SERIES WON"
                        : complete         ? "RED TAKES IT"
                        : g.phase == FIRST ? "YOU WIN"
                                           : "RED WINS";
  resultHeader(message, title ? shellInk(showdown.award) : g.phase == FIRST ? AQUA : CW_WHITE);
  char text[80], margin[24];
  raceMargin(margin, sizeof margin);
  snprintf(text, sizeof text, "%s     /     %s", g.phase == FIRST ? "You" : "Red", margin);
  resultValue("ROUND MARGIN", text, 1194, 417, CW_WHITE);
  int posted = showdown.round - !!g.practice;
  snprintf(text, sizeof text, "%d  -  %d", showdown.wins, posted - showdown.wins);
  resultValue("YOU   /   RED", text, 1581, 417, AQUA);
  resultLine(522);
  showdownRows(1197, 563, 54);
  if (g.practice)
    railTitle(heavy, "Retry this round to score", 1194, 753, 32, .3f, APRICOT);
  else if (title) {
    snprintf(text, sizeof text, "%s HELMET%s", shellNames[showdown.award],
             showdown.upgrade ? "    /    UNLOCKED" : "");
    railTitle(heavy, text, 1194, 753, 30, .3f, shellInk(showdown.award));
    if (showdown.wins == DUELS) {
      snprintf(text, sizeof text, "%.3f s", showdown.total * .001);
      railTitle(heavy, text, 1681, 753, 31, .1f, CW_WHITE);
    }
  } else if (complete)
    railTitle(heavy, "Win two of three for Silver", 1194, 753, 30, 1, APRICOT);
  else {
    snprintf(text, sizeof text, "%sNEXT    %s", newBest ? "NEW BEST    /    " : "",
             duelNames[showdownRace(&showdown, showdown.round + 1)]);
    railTitle(heavy, text, 1194, 753, 30, 1, APRICOT);
  }
}

static void raceControls(void) {
  shadeEdge(845, 1080, C(0x08142100), C(0x081421e6));
  startButton();
  if (showdown.round > 1 || pursuit.leg == 2)
    railTitle(heavy, g.direct ? "DIRECT" : "ASSISTED", 426, 956, 30, 1, MIST);
  else
    keyLine(g.direct ? "{brake}   Direct" : "{brake}   Assisted", 426, 956, 34, MIST);
  if (g.river.open) {
    keyLine(lowCloud ? "{left}   Cloud sea" : "{left}   Clear", 729, 956, 32, MIST);
    keyLine(lateLight ? "{right}   Evening" : "{right}   Midday", 1027, 956, 32, MIST);
    keyLine("{camera}   View", 1320, 956, 32, MIST);
    keyLine("{back}   Routes", 1579, 956, 32, MIST);
    return;
  }
  keyLine(lateLight ? "{left|right}   Evening" : "{left|right}   Midday", 774, 956, 34, MIST);
  keyLine("{camera}   View", 1158, 956, 34, MIST);
  keyLine("{back}   Routes", 1533, 956, 34, MIST);
}
// The River Run fits on one descent. Keep the approach visible even
// when the steering reminder and the landing gauge are up together.
static void riverTime(char *text, size_t size, int ms) {
  if (wholeRidge(&g))
    snprintf(text, size, "%d:%02d.%03d", ms / 60000, ms / 1000 % 60, ms % 1000);
  else
    snprintf(text, size, "%.3f s", ms * .001);
}
#include "crosshud.inc"
static void riverIntro(void) {
  if (g.four.active) {
    fourGrid();
    return;
  }
  skyBand(0, 948, 0, 1080, C(0x03131ff2), C(0x03131f00));
  wordmark(90, 93);
  const char *location = wholeRidge(&g) ? "CROWNLINE    /    FULL DESCENT"
                         : g.river.open == UPPER_RIDGE ? "CROWNLINE    /    SUMMIT"
                         : g.river.open    ? "CROWNLINE    /    LOWER MOUNTAIN"
                                           : "CROWNLINE    /    HEAD TO HEAD";
  if (pursuit.leg)
    location = pursuit.leg == 1 ? "PURSUIT    /    1 OF 2" : "PURSUIT    /    FINAL";
  railTitle(heavy, location, 92, 270, 29, 2, APRICOT);
  if (showdown.round)
    showdownGrid();
  static const char *crossing[] = {"from the summit to the far bank.", "along the exposed ridge.",
                                   "down two wet headwalls.", "over two drops above the city.",
                                   "over the crest of Crownline.", "from summit to valley floor."};
  static const char *start[] = {"Beat the red jersey across the stream.",
                                "Red starts 3 m behind you at speed.", "Follow Red through the spray.",
                                "Cut inside Red to shorten each turn.",
                                "Chase Red out of the hollow.",
                                "Four sectors. Beat Red to the line."};
  static const char *first[] = {"Hold {down} to tuck in behind red.",
                                "Hold {down} to tuck. Release in the air.",
                                "Hold {down} to draft behind Red.",
                                "Steer {left|right} across the grass.",
                                "Hold {down} to tuck. Release in the air.",
                                "Hold {down} to tuck behind Red."};
  static const char *second[] = {"Steer {left|right} to pass.", "Press {down} as you descend to pump.",
                                 "Steer {left|right} out of the wet rut to pass.",
                                 "Hold {down} to tuck on the steep pitches.",
                                 "Tap {down} before landing to pump.",
                                 "Release in air. Tap {down} to pump."};
  int id = duelID(&g);
  railTitle(heavy, duelNames[id], 84, 358, 113, -3, CW_WHITE);
  char text[96];
  snprintf(text, sizeof text, "%d m %s", (int)roundf(duelLength()), crossing[id]);
  railTitle(sans, text, 94, 470, 33, .2f, CW_WHITE);
  if (pursuit.leg == 1)
    snprintf(text, sizeof text, "Carry up to 6 m to Open Ridge.");
  else if (pursuit.leg == 2) {
    if (pursuit.carry)
      snprintf(text, sizeof text, "%s %.2f m ahead. First across wins.",
               pursuit.carry > 0 ? "You start" : "Red starts", fabsf(pursuit.carry * .01f));
    else
      snprintf(text, sizeof text, "Start level. First across wins.");
  } else
    snprintf(text, sizeof text, "%s", start[id]);
  railTitle(sans, text, 94, 518, 33, .2f, CW_WHITE);
  keyLine(first[id], 94, 611, 32, AQUA);
  keyLine(second[id], 94, 666, 32, CW_WHITE);
  if (g.river.open) {
    float top = elevation(CROWNLINE, id == OPEN_RIDGE ? RIDGE_START : 0);
    snprintf(text, sizeof text, "%d m    /    VERTICAL DROP",
             (int)roundf(top - elevation(CROWNLINE, raceLine(&g))));
    railTitle(heavy, text, 94, 813, 31, 1, APRICOT);
    if (pursuit.leg == 1)
      keyLine("{display}   Return to a single race", 94, 862, 32, CW_WHITE);
    else if (pursuit.leg == 2)
      railTitle(sans, "Crosswind    /    Less shelter behind Red", 94, 862, 32, .2f, CW_WHITE);
    else {
      keyLine(id == OPEN_RIDGE ? "{up|down}   Sun Bowl" : "{up|down}   Open Ridge", 94, 862, 32, CW_WHITE);
      keyLine("{display}   Pursuit", 440, 862, 32, AQUA);
      if (!wholeRidge(&g))
        keyLine("{enduro}   Enduro", 669, 862, 32, AQUA);
    }
  } else if (showdown.round <= 1) {
    snprintf(text, sizeof text, "{up|down}   %s  %d / %d       {jump}   %s",
             showdown.round ? "Opener" : "Race", id + 1, DUELS, duelNames[(id + 1) % DUELS]);
    keyLine(text, 94, 790, 32, AQUA);
    keyLine(showdown.round ? "{display}   Single race" : "{display}   Showdown    /    Win two of three", 94,
            848, 32, CW_WHITE);
  }
  if (raceShell) {
    snprintf(text, sizeof text, "%s    /    HELMET + BARS", shellNames[raceShell]);
    railTitle(heavy, text, 94, 170, 27, 1, shellInk(raceShell));
  }
  if (pursuit.leg && pursuit.best) {
    snprintf(text, sizeof text, "BEST MARGIN    %.2f m", pursuit.best * .01);
    railTitle(heavy, text, 94, 737, 32, 1, AQUA);
  } else if (!pursuit.leg && riverBest) {
    char elapsed[32];
    riverTime(elapsed, sizeof elapsed, riverBest);
    snprintf(text, sizeof text, "BEST WIN    %s", elapsed);
    railTitle(heavy, text, 94, 737, 32, 1, APRICOT);
  }
  raceControls();
}

static void enduroHud(void) {
  RiverRun *race = &g.river;
  for (int i = 0; i <= ENDURO_CHECKS; ++i) {
    cw_color ink = i > race->sector ? C(0x4f6577ff)
                   : i == race->sector ? CW_WHITE
                   : race->redSplit[i] && race->split[i] > race->redSplit[i] ? APRICOT : AQUA;
    box(98 + 98 * i, 45, 92, i == race->sector ? 9 : 6, ink);
  }
  if (!race->sector)
    return;
  int i = race->sector - 1;
  int tick = race->split[i];
  if (g.tick - tick >= 158)
    return;
  int best = riverBest ? enduroSplit(records, g.direct, i) : 0;
  char text[64];
  box(245, 265, 386, 90, INK);
  if (best) {
    snprintf(text, sizeof text, "SPLIT %d    /    VS BEST", i + 1);
    label(heavy, text, 245, 244, 22, 1.1f, MIST);
    snprintf(text, sizeof text, "%+.2f s", (tick - best) / 60.);
    label(heavy, text, 245, 283, 36, .3f, tick <= best ? AQUA : APRICOT);
  } else {
    snprintf(text, sizeof text, "SPLIT %d    /    %s", i + 1,
             i == 0 ? "HIGH WIRE" : i == 1 ? "AFTER RAIN" : "OPEN RIDGE");
    label(heavy, text, 245, 244, 22, 1.1f, MIST);
    riverTime(text, sizeof text, (tick * 1000 + 30) / 60);
    label(heavy, text, 245, 283, 36, .3f, CW_WHITE);
  }
}
static void riverHud(void) {
  if (g.four.active) {
    fourHud();
    return;
  }
  float lead = g.river.margin;
  cw_color ink = lead >= 0 ? AQUA : APRICOT;
  char gap[36];
  if (fabsf(lead) < 1)
    snprintf(gap, sizeof gap, "%+d cm", (int)copysignf(fmaxf(1, roundf(fabsf(lead) * 100)), lead));
  else
    snprintf(gap, sizeof gap, "%+.1f m", lead);
  box(245, 95, 386, 96, INK);
  railTitle(heavy, lead >= 0 ? "1 / 2" : "2 / 2", 74, 91, 40, 0, CW_WHITE);
  railTitle(heavy, gap, 216, 91, 43, -.45f, ink);
  box(245, 141, 386, 5, C(0x4f6577ff));
  if (g.draft > .025f) {
    float w = fminf(g.draft, 1) * shelter(&g) * 386;
    box(52 + w * .5f, 141, w, 5, AQUA);
  }
  if (wholeRidge(&g))
    enduroHud();
  if (pursuit.leg) {
    cw_color opening = pursuit.carry < 0 ? APRICOT : pursuit.carry > 0 ? AQUA : MIST;
    box(147, 45, 190, 8, pursuit.leg == 1 ? CW_WHITE : opening);
    box(343, 45, 190, 8, pursuit.leg == 1 ? C(0x4f6577ff) : CW_WHITE);
  }
  if (showdown.round) {
    // The three slots sit clear of the steering tips and landing gauge.
    for (int i = 0; i < DUELS; ++i) {
      int score = showdown.time[i];
      cw_color fill = score > 0                 ? AQUA
                      : score < 0               ? C(0xff6251ff)
                      : i + 1 == showdown.round ? CW_WHITE
                                                : C(0x4f6577ff);
      box(114 + i * 131, 45, 122, i + 1 == showdown.round ? 9 : 6, fill);
    }
  }
  if (!cw_shell_prompts_shown())
    return;
  if (g.river.open) {
    float look = fminf(raceLine(&g), g.s + fminf(12, .61f * g.speed));
    float cut = ridgeApex(look) * (wholeRidge(&g) ? ridgeMeadow(look) : 1);
    float room = raceRim(g.s, -1) + g.x;
    bool edge = room < 1.6f && g.slide < .4f;
    const char *tip = edge ? "CLIFF ON LEFT"
                      : fabsf(lead) < 2.65f && fabsf(g.duel.line - g.x) > .49f
                          ? (g.duel.line > g.x ? "RED ON RIGHT" : "RED ON LEFT")
                      : g.duel.blocked ? "MOVE OUT TO PASS"
                      : g.bike.airTicks || look == raceLine(&g) ? NULL
                      : cut > 2.33f && g.x < 1 ? "CUT RIGHT"
                      : cut < -2.33f && g.x > -1 ? "CUT LEFT"
                      : g.draft > .52f ? "DRAFTING" : NULL;
    if (tip) {
      box(245, 181, 386, 66, INK);
      label(heavy, tip, 245, 181, 27, 1, edge || g.duel.blocked ? APRICOT : AQUA);
    }
  } else if (g.river.rain) {
    const char *tip = g.duel.blocked ? "MOVE OUT TO PASS"
                      : fabsf(lead) < 2.65f && fabsf(g.duel.line - g.x) > .49f
                          ? (g.duel.line > g.x ? "RED ON RIGHT" : "RED ON LEFT")
                      : !g.bike.airTicks && rainWater(g.s, g.x) > .45f ? "DEEP RUT"
                      : g.draft > .52f                                 ? "DRAFTING"
                                                                       : NULL;
    if (tip) {
      box(245, 181, 386, 66, INK);
      label(heavy, tip, 245, 181, 27, 1, g.duel.blocked ? APRICOT : AQUA);
    }
  } else if (g.river.wire) {
    if (fabsf(lead) < 3.2f && fabsf(g.duel.line - g.x) > .51f) {
      box(245, 181, 386, 66, INK);
      label(heavy, g.duel.line > g.x ? "RED ON RIGHT" : "RED ON LEFT", 245, 181, 27, 1, APRICOT);
    } else if (!g.crouch && !g.bike.airTicks) {
      box(245, 181, 386, 66, INK);
      keyLine("Hold  {down}  to tuck", 92, 181, 30, CW_WHITE);
    }
  } else if (fabsf(lead) < .42f && g.s > 105) {
    box(245, 181, 386, 66, INK);
    label(heavy, "NECK AND NECK", 245, 181, 27, 1, CW_WHITE);
  } else if (lead >= 0) {
    if (g.s > 92 || (g.river.passes && g.duel.ahead < 72)) {
      box(245, 181, 386, 66, INK);
      label(heavy, "HOLD THE LEAD", 245, 181, 27, 1, AQUA);
    }
  } else if (lead > -5.6f && !g.bike.airTicks && !g.duel.passing) {
    box(245, 181, 386, 66, INK);
    keyLine("Pass   {left|right}", 121, 181, 32, CW_WHITE);
  } else if (!g.crouch && !g.bike.airTicks && !g.rear) {
    box(245, 181, 386, 66, INK);
    keyLine("Hold  {down}  to tuck", 92, 181, 30, CW_WHITE);
  } else if (g.draft > .55f && lead < -5) {
    box(245, 181, 386, 66, INK);
    label(heavy, "DRAFTING", 245, 181, 26, 1, AQUA);
  }
}
// In the final seconds compare the two timing marks. Drop the trick
// prompts once a new trick could only land beyond the finish.
static void riverSplit(void) {
  if (g.four.active) {
    fourSplit();
    return;
  }
  float distance = wheelDistance(raceLine(&g));
  box(1685, 208, 370, 92, INK);
  for (int i = 0; i < 2; ++i) {
    float station = i ? g.rival : g.s;
    float metres = fmaxf(0, distance - wheelDistance(station));
    float y = i ? 226 : 189;
    float x = 1843 - 228 * fminf(1, metres / 32);
    cw_color ink = i ? C(0xff5a41ff) : AQUA;
    railTitle(heavy, i ? "#8" : "YOU", 1520, y, 24, 1, i ? ink : CW_WHITE);
    cw_r2d_line(V(1615, y), V(1843, y), 3, C(0x5a7183ff));
    cw_r2d_line(V(1615, y), V(x, y), 5, ink);
    box(x, y, 9, 19, ink);
  }
  cw_r2d_line(V(1846, 173), V(1846, 243), 3, CW_WHITE);
}
static void raceMargin(char *text, size_t size) {
  float gap = fabsf(g.river.margin);
  if (gap < .005f)
    snprintf(text, size, "%s", gap > 0 ? "Under 1 cm" : "Level");
  else if (gap < 1)
    snprintf(text, size, "%d cm", (int)roundf(100 * gap));
  else
    snprintf(text, size, "%.2f m", gap);
}
static void photoResult(void) {
  bool won = g.phase == FIRST;
  char text[72], margin[30];
  raceMargin(margin, sizeof margin);
  shadeEdge(0, 212, C(0x04111cee), C(0x04111c00));
  shadeEdge(865, 1080, C(0x04111c00), C(0x04111cf6));
  if (g.four.active) {
    // Look down the timing plane. A coloured cross marks each bike's
    // transponder. Rotating the camera keeps both marks on the bikes.
    box(960, 535, 5, 790, C(0x08131775));
    box(960, 535, 1.5f, 790, C(0xf9fdffaf));
    box(960, 140, 22, 3, CW_WHITE);
    box(960, 930, 22, 3, CW_WHITE);
    for (int i = 0; i < 2; ++i) {
      cw_vec2 at = photoChip[i];
      if (at.y < 125 || at.y > 939)
        continue;
      cw_color chip = i ? crossColor(g.four.leader) : AQUA;
      box(at.x, at.y, 34, 8, INK);
      box(at.x, at.y, 8, 34, INK);
      box(at.x, at.y, 28, 3, chip);
      box(at.x, at.y, 3, 28, chip);
    }
  }
  railTitle(heavy, "PHOTO FINISH", 76, 82, 44, 1.25f, CW_WHITE);
  const char *verdict = won ? "YOU WIN" : g.four.active ? crossRank[g.four.place - 1] : "RED WINS";
  snprintf(text, sizeof text, "%s     /     %s", verdict, margin);
  label(heavy, text, 960, 82, 45, .8f, won ? AQUA : APRICOT);
  riverTime(text, sizeof text, g.river.time);
  label(heavy, text, 1715, 82, 44, .83f, CW_WHITE);
  snprintf(text, sizeof text, "{pedal}  %s     {back}  Routes",
           pursuit.leg && !g.practice   ? pursuit.leg == 1 ? "Next" : "Rematch"
           : !showdown.round || g.practice ? "Retry"
           : showdown.round == DUELS     ? "Rematch"
                                         : "Next");
  char controls[192];
  snprintf(controls, sizeof controls,
           "{left|right}  Rotate     {up|down}  Zoom     {display}  Hide     "
           "{camera}  Angle     %s",
           text);
  prompt(controls, 960, 984, 33);
}
static void pursuitResult(void) {
  bool summit = pursuit.leg == 1;
  bool won = g.phase == FIRST;
  const char *lead = !pursuit.carry ? "LEVEL" : won ? "YOU LEAD" : "RED LEADS";
  resultHeader(g.practice ? "PRACTICE" : summit ? lead : won ? "YOU WIN" : "RED WINS", won ? AQUA : CW_WHITE);
  char text[72];
  raceMargin(text, sizeof text);
  resultValue("MARGIN", text, 1194, 420, won ? AQUA : APRICOT);
  riverTime(text, sizeof text, g.river.time);
  resultValue(won ? "YOUR TIME" : "RED'S TIME", text, 1520, 420, CW_WHITE);
  resultLine(532);
  if (summit && g.practice)
    snprintf(text, sizeof text, "—");
  else
    snprintf(text, sizeof text, "%+.2f m", pursuit.carry * .01);
  resultValue(summit ? "NEXT START" : "AT START", text, 1194, 586, CW_WHITE);
  if (pursuit.best)
    snprintf(text, sizeof text, "%.2f m", pursuit.best * .01);
  else
    snprintf(text, sizeof text, "—");
  resultValue(pursuit.upgrade ? "NEW BEST" : "BEST MARGIN", text, 1520, 586, pursuit.upgrade ? AQUA : CW_WHITE);
  const char *note = g.practice      ? "Practice    /    Retry to count"
                     : summit        ? "Next    /    Open Ridge"
                     : !won          ? "Red takes the pursuit"
                     : pursuit.carry < 0 ? "Comeback win"
                                         : "Pursuit won";
  railTitle(heavy, note, 1194, 747, 31, .7f, APRICOT);
}
static void enduroResult(void) {
  static const char *gate[] = {"High Wire", "After Rain", "Open Ridge"};
  char text[72], best[32];
  railTitle(sans, "SPLIT", 1194, 557, 23, 1.5f, MIST);
  railTitle(sans, "ELAPSED", 1432, 557, 23, 1.5f, MIST);
  railTitle(sans, "VS RED", 1681, 557, 23, 1.5f, MIST);
  for (int i = 0; i < ENDURO_CHECKS; ++i) {
    float y = 598 + i * 41;
    int tick = g.river.split[i], red = g.river.redSplit[i];
    railTitle(sans, gate[i], 1194, y, 30, .4f, CW_WHITE);
    if (tick)
      riverTime(text, sizeof text, (tick * 1000 + 30) / 60);
    else
      snprintf(text, sizeof text, "—");
    railTitle(heavy, text, 1432, y, 30, .4f, CW_WHITE);
    if (tick && red)
      snprintf(text, sizeof text, "%+.2f s", (tick - red) / 60.);
    else
      snprintf(text, sizeof text, "—");
    railTitle(heavy, text, 1681, y, 30, .4f, !tick || !red ? MIST : tick <= red ? AQUA : APRICOT);
  }
  resultLine(713);
  snprintf(text, sizeof text, "%d LEAD CHANGE%s", g.river.passes, g.river.passes == 1 ? "" : "S");
  railTitle(heavy, text, 1194, 760, 25, .5f, CW_WHITE);
  if (riverBest) {
    riverTime(best, sizeof best, riverBest);
    snprintf(text, sizeof text, "%s   %s", newBest ? "NEW BEST" : "BEST WIN", best);
  } else if (g.hands.landed)
    snprintf(text, sizeof text, "%d NO HANDER%s", g.hands.landed, g.hands.landed == 1 ? "" : "S");
  else
    snprintf(text, sizeof text, "%d PUMPS   /   %d TAPS", g.pumps, g.tap.landed);
  railTitle(heavy, text, 1503, 760, 25, .35f, newBest ? AQUA : APRICOT);
}
static void riverResult(void) {
  if (g.four.active) {
    fourResult();
    return;
  }
  if (pursuit.leg) {
    pursuitResult();
    return;
  }
  if (showdown.round) {
    showdownResult();
    return;
  }
  char text[72];
  bool won = g.phase == FIRST;
  resultHeader(g.practice ? "PRACTICE" : won ? "YOU WIN" : "RED WINS", won ? AQUA : CW_WHITE);
  riverTime(text, sizeof text, g.river.time);
  resultValue(won ? "YOUR TIME" : "RED'S TIME", text, 1194, 420, CW_WHITE);
  raceMargin(text, sizeof text);
  resultValue("MARGIN", text, 1520, 420, won ? AQUA : APRICOT);
  resultLine(532);
  if (wholeRidge(&g)) {
    enduroResult();
    return;
  }
  if (riverBest)
    riverTime(text, sizeof text, riverBest);
  else
    snprintf(text, sizeof text, "—");
  resultValue(newBest ? "NEW BEST" : "BEST WIN", text, 1194, 586, newBest ? AQUA : CW_WHITE);
  resultNumber("LEAD CHANGES", g.river.passes, 1520, 586);
  if (g.river.open && !g.practice) {
    if (g.hands.landed) {
      snprintf(text, sizeof text, "%d NO HANDER%s    /    BEST   %.2f s", g.hands.landed,
               g.hands.landed == 1 ? "" : "S", g.hands.best / 60.f);
      railTitle(heavy, text, 1194, 747, 30, .8f, APRICOT);
    } else if (g.tap.landed) {
      snprintf(text, sizeof text, "%d BRAKE TAP%s    /    %d PUMP%s", g.tap.landed,
               g.tap.landed == 1 ? "" : "S", g.pumps, g.pumps == 1 ? "" : "S");
      railTitle(heavy, text, 1194, 747, 30, .8f, APRICOT);
    } else if (!g.pumps && !won)
      keyLine("Tap {down} just before you land to pump.", 1194, 746, 28, AQUA);
    else
      keyLine("In the air, hold {brake} and release in green.", 1194, 746, 28, AQUA);
  } else if (g.river.rain && !g.practice) {
    if (won) {
      snprintf(text, sizeof text, "PEAK    %.1f km/h", 3.6f * g.fastest);
      railTitle(heavy, text, 1194, 747, 30, .8f, APRICOT);
    } else
      keyLine("Tuck behind Red. Steer out to pass.", 1194, 746, 29, AQUA);
  } else if (g.river.wire && !g.practice) {
    if (won) {
      snprintf(text, sizeof text, "%s    /    %d PUMP%s", newBest ? "NEW BEST" : "HIGH WIRE", g.pumps,
               g.pumps == 1 ? "" : "S");
      railTitle(heavy, text, 1194, 747, 30, .8f, APRICOT);
    } else
      keyLine("Release in the air. Tap {down} as you descend.", 1194, 746, 28, AQUA);
  } else if (g.practice || won)
    railTitle(heavy,
              g.practice ? "PRACTICE    /    NO RECORD"
              : newBest  ? "FASTEST CROSSING"
                         : "RIVER RUN",
              1194, 747, 30, .8f, APRICOT);
  else if (g.river.passes)
    keyLine("Tuck  {down}  after the pass", 1194, 746, 30, AQUA);
  else
    keyLine("Hold {down} to draft, then steer {left|right} to pass", 1194, 746, 28, AQUA);
}
