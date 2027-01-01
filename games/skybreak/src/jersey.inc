// Time, relative position and a single cue share the left edge. Leave
// the view down the centre of the trail clear during a close pass.
static void breakawayHud(void) {
  const Duel *d = &g.duel;
  if (!(d->time || d->notice || d->refused))
    return;
  int y = g.direct ? 285 : 47;
  if (d->refused) {
    const char *cue = g.s + 32 >= length(g.route) ? "Too close to finish"
                      : g.bike.airTicks           ? "Land first"
                      : g.bike.speed < 4          ? "Build speed"
                                                  : "Follow the red jersey";
    box(236, y + 35, 366, 70, INK);
    label(heavy, cue, 236, y + 33, 28, .1f, CW_WHITE);
    return;
  }
  bool hold = d->ahead > 0;
  bool gold = d->won && d->elapsed <= GOLD_CHASE;
  cw_color accent = gold ? C(0xffcd57ff) : d->notice && !d->won ? APRICOT : AQUA;
  box(234, y + 76, 362, 152, INK);
  box(58, y + 76, 8, 152, accent);
  railTitle(heavy, "BREAKAWAY", 80, y + 30, 22, 1.5f, CW_WHITE);
  char clock[32], labelText[64];
  snprintf(clock, sizeof clock, "%.1f s", (d->notice ? d->elapsed : d->time) / 60.f);
  label(heavy, clock, 350, y + 30, 25, .2f, accent);
  if (d->notice) {
    const char *result = !d->won      ? "RED GOT AWAY"
                         : g.practice ? "PASS COMPLETE"
                         : gold       ? "GOLD JERSEY"
                                      : "RED JERSEY";
    railTitle(heavy, result, 80, y + 74, 33, 0, accent);
    if (g.practice)
      snprintf(labelText, sizeof labelText, "Practice");
    else if (!d->won)
      snprintf(labelText, sizeof labelText, "Follow the wheel, then pass");
    else if (g.jersey < (gold ? 2 : 1))
      snprintf(labelText, sizeof labelText, "Wear it on your next ride");
    else if (!gold)
      snprintf(labelText, sizeof labelText, "Gold at 10 seconds");
    else
      snprintf(labelText, sizeof labelText, "%d of %d won this ride", d->wins, d->attempts);
    railTitle(sans, labelText, 80, y + 116, 23, 0, CW_WHITE);
    return;
  }
  snprintf(labelText, sizeof labelText, "%.1f m   %s", fabsf(d->gap), d->gap > 0 ? "BACK" : "AHEAD");
  railTitle(heavy, labelText, 80, y + 69, 31, .1f, hold ? accent : CW_WHITE);
  if (hold)
    railTitle(heavy, "HOLD THE LEAD", 80, y + 109, 22, 1.4f, accent);
  else if (d->gap < .6f)
    railTitle(heavy, "PUSH AHEAD", 80, y + 109, 22, 1.5f, APRICOT);
  else if (d->passing)
    railTitle(heavy, "RIDE CLEAR", 80, y + 109, 22, 1.4f, accent);
  else if (d->gap < 4.8f || d->blocked)
    keyLine("{left|right}   Pull alongside", 80, y + 109, 24, CW_WHITE);
  else
    keyLine("{down}   Tuck and draft", 80, y + 109, 24, CW_WHITE);
  float closing = turnProgress(1 - d->gap / 5.3f);
  float width = 305 * (hold ? (float)d->ahead / HOLD_LEAD : d->passing ? closing : g.draft);
  box(232, y + 134, 305, 5, C(0x436480ff));
  if (width >= 1)
    box(79.5f + .5f * width, y + 134, width, 5, hold ? accent : APRICOT);
}
