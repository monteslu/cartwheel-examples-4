// While stationary the bike stays planted, including on Direct. The
// D-pad and right stick now move the camera at a constant screen speed.
// Leave the aim alone on release so the player can watch the valley.
static bool canLookOut(void) {
  return g.trail && !g.trap.id && !g.river.active && g.phase == RACING && !g.bike.airTicks &&
         g.bike.speed <= .045f;
}
static void outlookInput(const bool *held, const bool *tap, cw_vec2 look) {
  if (!held[3] || !canLookOut()) {
    g.scope = 0;
    return;
  }
  if (tap[4]) {
    g.scope = g.scope ? 0 : 1;
    g.pan = 1.38f * g.lookX;
    g.tilt = fminf(1.48f, .19f + atanf(.68f * tanf(incline(g.s))) + .48f * g.lookY);
    hitSound(PAWL, .23f, 1, 0);
  }
  if (!g.scope)
    return;
  if (tap[2]) {
    g.scope = g.scope % 3 + 1;
    hitSound(PAWL, .23f, 1 + .1f * g.scope, 0);
  }
  float gain = .0235f / viewPower(g.scope);
  float x = look.x + (held[1] - held[0]), y = look.y + (held[8] - held[9]);
  g.pan += gain * fminf(1, fmaxf(-1, x));
  g.tilt = fminf(1.48f, fmaxf(-1.43f, g.tilt + gain * fminf(1, fmaxf(-1, y))));
}
static void outlookStrip(void) {
  box(960, 985, 1190, 78, INK);
  const char *power = g.scope == 1 ? "1x" : g.scope == 2 ? "3x" : "7x";
  label(heavy, power, 443, 980, 40, .7f, AQUA);
  keyLine("{left|right} {up|down}   Pan", 518, 984, 29, CW_WHITE);
  keyLine("{pedal}   Zoom", 810, 984, 29, CW_WHITE);
  keyLine("{display}   Hide", 1059, 984, 29, CW_WHITE);
  keyLine("{jump}   Close", 1301, 984, 29, CW_WHITE);
}
