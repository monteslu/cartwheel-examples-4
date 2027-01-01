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
