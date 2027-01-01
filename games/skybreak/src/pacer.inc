// Replay the gold run at the original 60 Hz, including every airborne
// sample and every crossing. No steering correction or rubber banding.
enum { PACER_TICKS = 1024 };
typedef struct {
  int route, number, finish;
  GhostPose tape[PACER_TICKS];
} Pacer;
static void chartSprint(Pacer *p, int k, int number) {
  if (p->number == number && p->route == k && p->finish)
    return;
  Ride r;
  reset(&r, k, true);
  startSprint(&r, number);
  p->finish = 0;
  p->route = k;
  p->number = number;
  for (;;) {
    p->tape[r.tick] = (GhostPose){r.s, r.x, r.height, r.slide, 0, 0};
    if (r.phase == FIRST && r.gates == SPRINT_GATES) {
      p->finish = r.tick;
      return;
    }
    if (r.phase != RACING || r.tick >= PACER_TICKS - 1)
      return;
    advance(&r, sprintSteer(&r), true, false, false);
  }
}
static float sprintDelta(const Pacer *p, const Ride *r) {
  // Ignore the fraction of the final simulation tick beyond the banner.
  if (r->phase == FIRST)
    return (sprintTime(r) - p->finish) / 60.f;
  int lo = 0, hi = p->finish;
  while (hi - lo > 1) {
    int i = (lo + hi) / 2;
    if (r->s >= p->tape[i].s)
      lo = i;
    else
      hi = i;
  }
  float station = p->tape[lo].s;
  float fraction = (r->s - station) / fmaxf(.001f, p->tape[hi].s - station);
  float delta = sprintTime(r) - lo - fraction;
  return fabsf(delta) < .5f ? 0 : delta / 60;
}
