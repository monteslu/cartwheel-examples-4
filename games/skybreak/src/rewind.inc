// Save the pre-input state. The fastest way to retry a lip is to branch
// before the bad input, including the steering velocity and crank phase.
enum { HISTORY = 361 };
typedef struct {
  Ride bike, save;
  ContactSample wheels[FIELD];
} Moment;
static Moment history[HISTORY];
static int oldest, latest, reviewing, retryApproach, approachTick;
static const Ride *previousRide(void) {
  if (g.tick <= oldest || g.tick > latest + 1 || reviewing || demo)
    return NULL;
  const Ride *r = &history[(g.tick - 1) % HISTORY].bike;
  return r->tick + 1 == g.tick && r->route == g.route && r->phase == RACING ? r : NULL;
}
static void startHistory(void) {
  oldest = g.tick;
  latest = g.tick - 1;
  reviewing = 0;
}
static void remember(void) {
  if (g.tick - oldest >= HISTORY)
    oldest = g.tick - HISTORY + 1;
  latest = g.tick;
  Moment *m = &history[g.tick % HISTORY];
  m->bike = g;
  m->save = checkpoint;
  for (int i = 0; i < FIELD; i++)
    m->wheels[i] = track[i][g.tick % TRAIL_TICKS];
}
static void seekRide(int tick) {
  if (tick < oldest)
    tick = oldest;
  if (tick > latest)
    tick = latest;
  Moment *m = &history[tick % HISTORY];
  g = m->bike;
  checkpoint = m->save;
  g.practice = 1;
  reviewing = 1;
  memset(track, 0, sizeof track);
  for (int t = tick; t >= oldest && tick - t < TRAIL_TICKS; --t)
    for (int i = 0; i < FIELD; ++i)
      track[i][t % TRAIL_TICKS] = history[t % HISTORY].wheels[i];
}
// Find a usable run-in rather than putting the player back on a skid,
// in the air, or on a narrowing shoulder with no time to correct.
// A short coast with neutral controls must survive the next half second.
static int findApproach(void) {
  int last = latest + 1 - (g.missedGap ? 86 : 73);
  if (last < oldest)
    last = oldest;
  for (int t = last; t >= oldest; --t) {
    Ride bike = history[t % HISTORY].bike;
    if (bike.height || bike.frontLift || bike.bankHeight > .16f || fabsf(bike.slide) > 2.7f ||
        dropRim(&bike, bike.s) + bike.x * bankSide(bike.route) < .7f)
      continue;
    bike.pulling = bike.crouch = 0;
    for (int j = 0; j < 32 && bike.phase == RACING; j++)
      advance(&bike, 0, true, false, false);
    if (bike.phase == RACING)
      return t;
  }
  return -1;
}
static void resumeApproach(void) {
  seekRide(approachTick);
  latest = g.tick - 1;
  reviewing = 0;
  waitingToRide = retryApproach = 1;
}
static void reviewBar(void) {
  char time[64];
  box(960, 930, 1090, 195, INK);
  snprintf(time, sizeof time, "REWIND    /    PRACTICE       -%.2f s", (latest + 1 - g.tick) / 60.f);
  label(heavy, time, 960, 873, 35, 1, CW_WHITE);
  float scale = 975.f / fmaxf(1, latest - oldest);
  box(960, 927, 975, 7, C(0x546878ff));
  // The orange spans show exactly where the tyres were airborne.
  for (int t = oldest; t <= latest; ++t) {
    if (!history[t % HISTORY].bike.height)
      continue;
    int begin = t;
    while (t < latest && history[(t + 1) % HISTORY].bike.height)
      ++t;
    box(472.5f + scale * (.5f * (t + begin) - oldest), 927, fmaxf(4, (t - begin) * scale), 8, ORANGE);
  }
  box(472.5f + scale * (g.tick - oldest), 927, 8, 35, C(0x91ffdaff));
  prompt("{brake}  Rewind      {left} {right}  Fine tune      {pedal}  Ride      {back}  Routes", 960, 980,
         30);
}
