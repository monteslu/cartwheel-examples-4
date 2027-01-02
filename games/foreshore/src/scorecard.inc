static const char *sectorName[SPRINTS] = {"THE PINES",      "THE STACKS", "WEST RIDGE",
                                          "THE SWITCHBACK", "PORT CUT",   "LIGHTHOUSE"};
static void marginText(char *text, size_t n) {
  if (g.phase == SHOULDER || g.phase == TRAFFIC) {
    snprintf(text, n, "%s", g.phase == SHOULDER ? "Off the road" : "Traffic collision");
    return;
  }
  float gap = fabsf(match.margin);
  const char *who = g.phase == WON ? "You" : "Blue";
  if (gap < .01f)
    snprintf(text, n, "%s by less than 1 cm", who);
  else if (gap < .995f)
    snprintf(text, n, "%s by %.0f cm", who, gap * 100);
  else
    snprintf(text, n, "%s by %.2f m", who, gap);
}
static void finishOverlay(void) {
  if (finishCam.hidden)
    return;
  const Race *r = &finishCam.run;
  char text[75];
  int end = finishCam.count - 1;
  bool last = finishCam.frame == end;
  float current = (float)(finishCam.frame - finishCam.first) / (end - finishCam.first);
  fade(0, 0, 1920, 208, C(0x080c19e7), C(0x080c1900), true);
  fade(0, 867, 1920, 213, C(0x080c1900), C(0x080c19f8), true);
  snprintf(text, sizeof text, "HEAT %d    /    %s", match.heat, sectorName[match.sector]);
  if (cup.state == CUP_RESULT)
    snprintf(text, sizeof text, "CUP FINAL");
  textLeft(heavy, text, 62, 68, 37, 1, CREAM);
  if (last)
    marginText(text, sizeof text);
  else
    snprintf(text, sizeof text, "%s    /    %.2f m", r->s > r->rival ? "Lead" : "Chase",
             fabsf(r->s - r->rival));
  label(heavy, text, 960, 68, 39, 0, CW_WHITE);
  label(heavy, finishCam.paused ? "PAUSED" : "HALF SPEED", 1689, 68, 30, 2, AQUA);
  pressure(current, 61, 943, 1798, ORANGE);
  slash(55 + current * 1798, 934, 12, 26, CREAM);
  action(last ? "{tuck}    Restart" : finishCam.paused ? "{tuck}    Play" : "{tuck}    Pause", 63, 992, 32);
  action("{left} {right}    Frame", 417, 992, 32);
  action("{camera}    Camera", 853, 992, 32);
  action("{ghost}    Hide", 1242, 992, 32);
  action("{back}    Results", 1612, 992, 32);
}
static void scorecard(void) {
  char text[84];
  snprintf(text, sizeof text, "HEAT %d    /    %s", match.heat, className[g.mode]);
  if (cup.state == CUP_RIDE)
    snprintf(text, sizeof text, "COAST CUP    /    FINAL");
  if (match.roll) {
    fade(0, 0, 1194, 1080, C(0x080c19e8), C(0x080c1900), false);
    ribbon(88, 165, 287);
    textLeft(heavy, text, 88, 231, 34, 3, CREAM);
    textLeft(heavy, sectorName[match.sector], 80, 327, 82, -2, CW_WHITE);
    textLeft(sans,
             cup.state == CUP_RIDE ? "Catch Blue before the line to win the Cup."
             : match.heat == 3     ? "Win this sprint for the match."
                                   : "First to two wins the match.",
             87, 417, 35, 0, CREAM);
    action("{tuck}    Hold to tuck", 89, 526, 37);
    int signal = 3 - (match.roll + 29) / 30;
    for (int i = 0; i < 3; i++)
      slash(85 + i * 109, 642, 93, 45, i <= signal ? ORANGE : C(0xffe7cc52));
    return;
  }
  if (g.phase == RIDING) {
    speedo();
    advisory(&g);
    points();
    snprintf(text, sizeof text, "HEAT %d      %d  -  %d", match.heat, match.wins, match.losses);
    if (cup.state == CUP_RIDE)
      snprintf(text, sizeof text, "CUP FINAL");
    slash(42, 223, 253, 53, INK);
    textLeft(heavy, text, 62, 249, 26, 1, CREAM);
    if (g.ticks - match.launch < 29) {
      slash(819, 195, 264, 73, AQUA);
      label(heavy, "GO", 960, 232, 41, 6, C(0x082036ff));
    }
    return;
  }
  bool over = matchOver(&match);
  fade(0, 0, 1386, 1080, C(0x080c19fc), C(0x080c1900), false);
  ribbon(88, 139, 286);
  snprintf(text, sizeof text, "HEAT %d    /    %s", match.heat, sectorName[match.sector]);
  textLeft(heavy, text, 87, 203, 33, 2, CREAM);
  const char *headline =
      over ? (match.wins == 2 ? "MATCH WON" : "MATCH LOST") : (g.phase == WON ? "HEAT WON" : "HEAT LOST");
  textLeft(heavy, headline, 78, 300, 98, -3, CW_WHITE);
  marginText(text, sizeof text);
  textLeft(sans, text, 89, 398, 38, 0, CREAM);
  textLeft(heavy, "YOU", 89, 516, 32, 2, ORANGE);
  textLeft(heavy, "BLUE", 89, 584, 32, 2, AQUA);
  for (int j = 0; j < HEATS; j++) {
    cw_color empty = C(0xdedde64a);
    slash(232 + 110 * j, 490, 96, 47, match.results[j] == WON ? ORANGE : empty);
    slash(232 + 110 * j, 558, 96, 47, match.results[j] && match.results[j] != WON ? AQUA : empty);
  }
  const char *tip = g.phase == SHOULDER  ? "Slide earlier and release before the exit."
                    : g.phase == TRAFFIC ? "Take the clear lane before the car arrives."
                    : over               ? "A new match changes the order of the sprints."
                    : match.heat == 2    ? "The next sprint decides the match."
                                         : "First to two wins the match.";
  textLeft(sans, tip, 89, 693, 32, 0, CREAM);
  action(over ? "{tuck}    New match" : "{tuck}    Next heat", 89, 780, 36);
  action("{slide}    Replay", 475, 780, 36);
  action("{back}    Title", 757, 780, 36);
  if (over)
    action("{ghost}    Same sprints", 89, 862, 35);
}
