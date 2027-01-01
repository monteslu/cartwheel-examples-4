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
  float offset = fminf(2.5f, fmaxf(-2.5f, g.x));
  float remaining = 45 * g.marker - g.s;
  box(1696, 227, 362, 116, INK);
  snprintf(text, sizeof text, "GATE  %02d    /   %.1f s", g.marker, remaining / g.speed);
  label(heavy, text, 1696, 201, 26, 1, CW_WHITE);
  box(1696, 249, 312, 8, C(0x4c667eff));
  box(1696 + target * 62, 249, 124 * gateTolerance(), 13, C(0x78f4b7ff));
  box(1696 + offset * 62, 249, 7, 34, CW_WHITE);
  if (remaining < 22 && fabsf(g.x - target) < gateTolerance())
    box(1696 + offset * 62, 249, 14, 16, CW_WHITE);
}
