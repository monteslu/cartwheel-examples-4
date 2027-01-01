// The balance indicator replaces the airtime display on rear contact.
// Keep the trail clear and the pitch marker in the rider's peripheral view.
static void manualHud(void) {
  char text[64];
  if (g.rear) {
    box(1685, 228, 370, 128, INK);
    bool ready = g.manualDistance >= 4 && g.manualTicks >= 18;
    bool high = g.frontLift >= MANUAL_WARNING;
    cw_color ink = g.overBalance || high ? APRICOT : ready ? AQUA : CW_WHITE;
    snprintf(text, sizeof text, "MANUAL    %.1f m", g.manualDistance);
    label(heavy, text, 1685, 189, 29, .3f, ink);
    box(1685, 224, 324, 9, C(0x48627aff));
    box(1652, 224, 140, 9, AQUA);
    box(1796, 224, 102, 9, ORANGE);
    box(1523 + 324 * g.frontLift, 224, 7, 22, CW_WHITE);
    if (g.overBalance)
      label(heavy, g.washout ? "TOO FAR" : "SET DOWN", 1685, 260, 23, 1, APRICOT);
    else if (!g.holdJump)
      prompt("Tap {jump} to keep up", 1685, 247, 25);
    else if (high)
      prompt("Release {jump}", 1685, 247, 27);
    else
      prompt(ready ? "Feather {jump} to balance" : "Hold {jump}", 1685, 247, 25);
  } else {
    if (!g.washout && g.manualEntry != MANUAL) {
      const char *entry = g.manualEntry == WHIP_PUMP ? "WHIP + PUMP + MANUAL"
                          : g.manualEntry == WHIP    ? "WHIP + MANUAL"
                                                     : "PUMP + MANUAL";
      box(1685, 218, 370, 108, INK);
      label(heavy, entry, 1685, 193, 25, .21f, APRICOT);
      snprintf(text, sizeof text, "%s    %.1f m", newManual ? "NEW BEST" : "CARRIED", g.lastManual);
      label(heavy, text, 1685, 239, 30, .41f, newManual ? AQUA : CW_WHITE);
      return;
    }
    box(1685, 204, 370, 80, INK);
    if (g.washout)
      label(heavy, "TOO FAR BACK", 1685, 204, 28, 1, APRICOT);
    else {
      snprintf(text, sizeof text, "%s    %.1f m", newManual ? "NEW BEST" : "MANUAL", g.lastManual);
      label(heavy, text, 1685, 204, 29, .41f, newManual ? AQUA : CW_WHITE);
    }
  }
}
