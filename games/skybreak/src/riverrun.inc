// No pace correction or catch-up in the River Run. Red rolls out
// from the same mark every time. The gap is the arc on the road.
void startRiverRun(Ride *r) {
  reset(r, CROWNLINE, true);
  startTrail(r);
  float lead = separation(r);
  float line = riderLine(r, r->rival, r->s);
  r->river = (RiverRun){.active = 1, .lead = -1, .margin = -lead};
  r->duel = (Duel){.attempts = 1, .distance = lead, .gap = lead, .line = line};
}
static void finishRiver(Ride *r, float prior, float priorRed) {
  if (r->phase != RACING)
    return;
  RiverRun *event = &r->river;
  // Interpolate the first crossing inside this simulation step. The
  // other rider is measured at that same instant, even on a dead heat.
  bool home = r->s >= RIVER_FINISH;
  bool away = r->rival >= RIVER_FINISH;
  if (home || away) {
    float bike = home ? (RIVER_FINISH - prior) / (r->s - prior) : 2;
    float red = away ? (RIVER_FINISH - priorRed) / (r->rival - priorRed) : 2;
    float fraction = fminf(bike, red);
    r->phase = bike <= red ? FIRST : SECOND;
    r->s = bike <= red ? RIVER_FINISH : prior + (r->s - prior) * fraction;
    r->rival = red <= bike ? RIVER_FINISH : priorRed + (r->rival - priorRed) * fraction;
    event->time = (int)roundf((r->tick - 1 + fraction) * (1000.f / 60));
  }
  event->margin = -separation(r);
  r->duel.gap = -event->margin;
  r->duel.ahead = event->margin >= 0 ? r->duel.ahead + 1 : 0;
  if (event->lead * event->margin < 0) {
    event->lead = -event->lead;
    event->passes++;
  }
}
