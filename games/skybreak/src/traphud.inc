static void trapIntro(void) {
  const Drop *run = &speedTraps[g.trap.id - 1];
  skyBand(0, 1066, 0, 1080, C(0x03131ff5), C(0x03131f00));
  wordmark(90, 93);
  char text[100];
  snprintf(text, sizeof text, "SPEED TRAP    /    %d OF %d", g.trap.id, TRAPS);
  railTitle(heavy, text, 92, 270, 29, 2, APRICOT);
  railTitle(heavy, run->name, 84, 358, 116, -3, CW_WHITE);
  const Beam goal = run->beams[TRAP_BEAMS - 1];
  snprintf(text, sizeof text, "%d m drop    /    Target %d km/h",
           (int)lroundf(elevation(CROWNLINE, run->start) - elevation(CROWNLINE, goal.s)), run->target);
  railTitle(sans, text, 94, 474, 35, .2f, CW_WHITE);
  railTitle(sans, "Clear all three gates to save your speed.", 94, 530, 32, .1f, CW_WHITE);
  keyLine("{left|right}   Line up between the flags", 94, 610, 32, AQUA);
  keyLine("{down}   Tuck to go faster", 94, 662, 32, CW_WHITE);
  if (trapBest) {
    snprintf(text, sizeof text, "BEST    %.2f km/h", trapBest * .01);
    railTitle(heavy, text, 94, 736, 32, 1, APRICOT);
  }
  snprintf(text, sizeof text, "{jump}   Next drop     %s", speedTraps[g.trap.id % TRAPS].name);
  keyLine(text, 94, 801, 32, AQUA);
  raceControls();
}
static void trapHud(void) {
  const Drop *run = &speedTraps[g.trap.id - 1];
  int n = g.trap.passed;
  if (n >= TRAP_BEAMS)
    return;
  const Beam gate = run->beams[n];
  char text[96];
  float distance = wheelDistance(gate.s) - wheelDistance(g.s);
  box(251, 112, 402, 130, INK);
  if (n < TRAP_BEAMS - 1)
    snprintf(text, sizeof text, "GATE %d", n + 1);
  else
    snprintf(text, sizeof text, "FINISH");
  label(heavy, text, 155, 87, 31, 1, CW_WHITE);
  snprintf(text, sizeof text, "%d m", (int)ceilf(distance));
  label(heavy, text, 349, 87, 34, 0, AQUA);
  // Same axes and aperture as the posts. Reading the line stays
  // possible when the next beam is hidden under the horizon.
  float limit = fminf(2.46f, fmaxf(-2.46f, g.x));
  bool linedUp = fabsf(g.x - gate.line) <= gate.radius;
  box(251, 135, 336, 6, C(0xa5bdce85));
  box(251, 135, 3, 26, C(0xa5bdcead));
  box(251 + gate.line * 68, 135, gate.radius * 136, 14, linedUp ? AQUA : APRICOT);
  box(251 + limit * 68, 135, 15, 36, INK);
  box(251 + limit * 68, 135, 9, 30, CW_WHITE);
  if (g.trap.flash) {
    box(251, 218, 402, 70, INK);
    if (g.trap.miss <= 0)
      snprintf(text, sizeof text, "CLEAR    %d / %d", g.trap.hits, TRAP_BEAMS);
    else
      snprintf(text, sizeof text, "MISSED BY %d cm", (int)ceilf(100 * g.trap.miss));
    label(heavy, text, 251, 217, 29, 1, g.trap.miss <= 0 ? AQUA : APRICOT);
  }
  box(1685, 99, 370, 104, INK);
  snprintf(text, sizeof text, "%d", (int)roundf(g.bike.speed * 3.6f));
  label(heavy, text, 1571, 86, 56, -1, CW_WHITE);
  label(heavy, "KM/H", 1571, 131, 21, 1, APRICOT);
  cw_r2d_line(V(1643, 65), V(1643, 132), 1.5f, C(0x90b5cb84));
  snprintf(text, sizeof text, "%d", run->target);
  label(heavy, text, 1755, 80, 37, 0, g.bike.speed * 3.6f >= run->target ? AQUA : CW_WHITE);
  label(heavy, "TARGET", 1755, 122, 23, 1, MIST);
}
static void trapResult(void) {
  const Drop *run = &speedTraps[g.trap.id - 1];
  bool hit = cleanTrap(&g);
  bool made = hit && g.trap.exitSpeed >= 100 * run->target;
  resultHeader(g.practice ? "PRACTICE"
               : !hit     ? "GATE MISSED"
               : made     ? "ON TARGET"
                          : "CLEAN RUN",
               made  ? AQUA
               : hit ? CW_WHITE
                     : APRICOT);
  char text[72];
  snprintf(text, sizeof text, "%.2f km/h", .01 * g.trap.exitSpeed);
  resultValue("AT THE LINE", text, 1194, 413, CW_WHITE);
  snprintf(text, sizeof text, "%d km/h", run->target);
  resultValue("TARGET", text, 1585, 413, made ? AQUA : MIST);
  resultLine(522);
  if (trapBest)
    snprintf(text, sizeof text, "%.2f km/h", trapBest * .01);
  else
    snprintf(text, sizeof text, "Open");
  resultValue("PERSONAL BEST", text, 1194, 586, newBest ? AQUA : CW_WHITE);
  snprintf(text, sizeof text, "%d / %d", g.trap.hits, TRAP_BEAMS);
  resultValue("GATES", text, 1585, 586, hit ? AQUA : APRICOT);
  if (!hit)
    snprintf(text, sizeof text, "Clear all three gates to set a record.");
  else if (g.practice)
    snprintf(text, sizeof text, "Retry from the start to save a speed.");
  else if (newBest)
    snprintf(text, sizeof text, "NEW BEST    /    %.2f s", g.tick / 60.f);
  else if (trapBest == g.trap.exitSpeed)
    snprintf(text, sizeof text, "MATCHED BEST");
  else
    snprintf(text, sizeof text, "%.2f km/h off your best", .01 * (trapBest - g.trap.exitSpeed));
  railTitle(heavy, text, 1193, 749, 31, .3f, newBest ? AQUA : MIST);
}
