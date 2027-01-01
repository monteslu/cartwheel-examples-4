// The strip represents a five metre cross section of the trail.
// Green follows the gate centre. The white needle is the front tyre.
static void flowLine(void) {
  char text[64];
  int count = length(g.route) / 45 - 1;
  box(1696, 100, 362, 112, INK);
  snprintf(text, sizeof text, "FLOW   %d / %d", g.centres, count);
  label(heavy, text, 1696, 78, 38, .5f, CW_WHITE);
  snprintf(text, sizeof text, "STREAK   %d", g.streak);
  label(heavy, text, 1696, 124, 27, 2, g.streak ? C(0x95ffceff) : C(0xffbd70ff));
  if (g.marker > count)
    return;
  float target = gate(g.route, g.marker);
  float outer = outsideGate(g.route, g.marker);
  float half = outer ? 4.32f : 2.5f, scale = outer ? 36 : 62;
  float origin = outer ? -1.94f : 0;
  float offset = fmaxf(-half, fminf(half, g.x - origin));
  float remaining = 45 * g.marker - g.s;
  box(1696, 227, 362, 116, INK);
  snprintf(text, sizeof text, "GATE  %02d    /   %.1f s", g.marker, remaining / g.speed);
  label(heavy, text, 1696, 201, 26, 1, CW_WHITE);
  box(1696, 249, 312, 8, C(0x4c667eff));
  if (outer)
    box(1696 + (outer - origin) * scale, 249, 2 * scale * gateTolerance(), 13, C(0x52ffebff));
  box(1696 + (target - origin) * scale, 249, 2 * scale * gateTolerance(), 13, C(0x78f4b7ff));
  box(1696 + offset * scale, 249, 7, 34, CW_WHITE);
  if (remaining < 22 &&
      (fabsf(g.x - target) < gateTolerance() || (outer && fabsf(g.x - outer) < gateTolerance())))
    box(1696 + offset * scale, 249, 14, 16, CW_WHITE);
}

static const char *copyName(int move) { return move == FLIP ? "BACKFLIP" : move == WHIP ? "WHIP" : "SPIN"; }
static void copyHud(void) {
  int count = copyTotal(g.route);
  char text[64];
  box(1664, 109, 426, 130, INK);
  snprintf(text, sizeof text, "MATCHES   %d / %d", g.matches, count);
  label(heavy, text, 1664, 83, 39, .1f, CW_WHITE);
  snprintf(text, sizeof text, "STREAK  %d      BONUS  %d", g.run, g.doubles);
  label(heavy, text, 1664, 127, 26, 1, g.run ? AQUA : MIST);
  float x = 376.f / count;
  for (int j = 0; j < count; ++j) {
    cw_color tint = j == g.attempts ? CW_WHITE : C(0x425a72ff);
    if (j < g.attempts)
      tint = g.pumpedMoves & (1u << j) ? C(0xffc862ff) : g.copiedMoves & (1u << j) ? AQUA : C(0xdf5a41ff);
    box(1476 + (j + .5f) * x, 159, x - 3, j == g.attempts ? 13 : 7, tint);
  }
  if (g.attempts == count)
    return;
  int move = copyMove(g.route, g.attempts);
  bool lead = fabsf(rivalAir(g.route, g.rival)) < 1;
  bool air = g.height > 0 && jumpOverGap(&g);
  box(1664, 239, 426, 107, INK);
  box(1456, 239, 10, 107, air ? AQUA : C(0xff5a42ff));
  label(heavy, air ? "YOUR TURN" : lead ? "WATCH #8" : "NEXT JUMP", 1664, 214, 22, 3, air ? AQUA : APRICOT);
  label(heavy, copyName(move), 1664, 254, 41, 1.5f, CW_WHITE);
}
static void copyGuide(void) {
  if (g.attempts >= copyTotal(g.route))
    return;
  int target = copyMove(g.route, g.attempts);
  bool jumping = g.height > 0 && jumpOverGap(&g);
  int gate = g.marker;
  while (gate * 45 < length(g.route) && !gap(g.route, gate))
    ++gate;
  float until = gate * 45 - gap(g.route, gate) - g.s;
  float window = jumpWindow(g.speed, gap(g.route, gate));
  if (!jumping && until > 53)
    return;
  box(271, 231, 440, 133, INK);
  if (jumping && g.peakKick >= .74f && fabsf(g.kick) > .24f) {
    label(heavy, "LET GO", 271, 203, 37, 1, APRICOT);
    label(sans, "Straighten the bike", 271, 251, 27, 0, CW_WHITE);
  } else if (jumping && (g.lift < 0 || g.spin || g.peakKick >= .74f)) {
    if (g.pumpReady) {
      label(heavy, "PUMP READY", 271, 229, 36, 1, AQUA);
    } else {
      label(heavy, g.lift < 0 ? "PUMP NOW" : "ON THE WAY DOWN", 271, 201, 32, 1, g.lift < 0 ? AQUA : MIST);
      prompt("Tap {down}  for a bonus", 271, 232, 30);
    }
  } else {
    label(heavy,
          jumping                      ? "NOW"
          : window < .7f && until < 15 ? "PEDAL"
                                       : "AFTER TAKEOFF",
          271, 201, 31, 1, jumping ? AQUA : MIST);
    prompt(target == FLIP   ? "Hold {up}  and tap {jump}"
           : target == WHIP ? "Hold  {brake} + {left|right}"
                            : "Tap  {jump}  to spin",
           271, 232, 31);
  }
  float time = jumping ? .5f - g.lift * .1f : 1 - fminf(1, fmaxf(0, until - window) / 53);
  box(271, 285, 385, 6, C(0x455568ff));
  box(79 + 192 * time, 285, 384 * time, 6, jumping ? AQUA : APRICOT);
}
static void copyResult(void) {
  const char *title = copyName(copyMove(g.route, g.attempts - 1));
  char text[80];
  if (g.response)
    snprintf(text, sizeof text, "%s    /    %s", title, g.response == 2 ? "MATCH + PUMP" : "MATCH");
  else if (g.flipNotice && g.spot < 0)
    snprintf(text, sizeof text, "%s",
             g.spot == -1   ? "EARLY    /    HOLD LONGER"
             : g.spot == -2 ? "LATE    /    LET GO SOONER"
                            : "WIDE    /    AIM FOR THE RUT");
  else if (g.sideways)
    snprintf(text, sizeof text, "SKID    /    LET GO SOONER");
  else
    snprintf(text, sizeof text, "MISSED    /    %s", title);
  box(960, 152, 633, 77, INK);
  label(heavy, text, 960, 152, 34, .7f, g.response == 2 ? C(0xffcd76ff) : g.response ? AQUA : APRICOT);
}
