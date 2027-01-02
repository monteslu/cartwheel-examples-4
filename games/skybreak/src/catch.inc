// The jump solver already predicts the landing station. Sum the
// unsteered lateral motion from this frame to contact. Keep the bars
// live while the line would land outside the shoulder.
static bool catchLine(const Ride *r) {
  const Wheels *w = &r->bike;
  if (w->touchdown >= raceLine(r))
    return false;
  float drag = 1.f - .71f / 60;
  float coast = drag * (1 - powf(drag, w->span - w->airTicks)) / .71f;
  float x = r->x + r->slide * coast;
  return x + dropRim(r, w->touchdown) >= .73f;
}
bool canLetGo(const Ride *r) {
  const Wheels *w = &r->bike;
  // Leave time to reach full extension before the entire green band.
  return r->river.open && r->phase == RACING && !r->scope && !r->hands.stage && !r->hands.blocked &&
         !r->tap.stage && !r->flip && !r->rear && !r->holdJump && !r->transfer.flight &&
         !r->pumpReady && !r->pulling && r->peakKick < .1f && w->span >= 67 &&
         w->airTicks >= 5 && r->height > .42f &&
         w->span - w->airTicks >= HAND_FIRST + HAND_OUT + HAND_HOLD - 1 && catchLine(r);
}
bool canCatch(const Ride *r) {
  int left = r->bike.span - r->bike.airTicks;
  return r->hands.stage == HAND_AWAY && r->hands.full >= HAND_HOLD && left >= HAND_LAST && left <= HAND_FIRST;
}
// Both wheels leave the ground before the hands come off. The return
// has its own duration so an early release can be seen in a replay.
static void releaseGrips(Ride *r, bool brake) {
  NoHander *a = &r->hands;
  if (!a->held)
    a->blocked = 0;
  if (!r->bike.airTicks)
    return;
  if (a->held && !brake && canLetGo(r)) {
    a->stage = HAND_AWAY;
    a->blocked = 1;
  }
  int left = r->bike.span - r->bike.airTicks;
  if (a->stage == HAND_AWAY) {
    if (left < HAND_LAST)
      a->stage = HAND_LATE;
    else if (!a->held || brake || r->holdJump)
      a->stage = !brake && !r->holdJump && canCatch(r) ? HAND_SET : HAND_EARLY;
    else {
      a->reach = fminf(1, a->reach + 1.f / HAND_OUT);
      if (a->reach == 1)
        ++a->full;
      return;
    }
  }
  if (a->reach) {
    // Keep a wheel rising to meet the rider on sloping landings from
    // leaving the hands hanging in space through the compression.
    float safety = r->lift < 0 ? ease(r->height, .03f, .67f) : 1;
    a->reach = fminf(safety, fmaxf(0, a->reach - 1.f / HAND_BACK));
    if (a->reach < .0001f)
      a->reach = 0;
  }
}
static bool landNoHander(Ride *r, float impact, bool clean) {
  NoHander *a = &r->hands;
  if (!a->stage)
    return false;
  if (a->stage == HAND_AWAY || a->reach > .16f)
    a->stage = HAND_LATE;
  a->reach = 0;
  if (a->stage == HAND_SET) {
    if (clean && impact > 0 && fabsf(r->slide) < 2.6f) {
      // A timed catch loads both arms before the fork bottoms out.
      // Restore part of the energy otherwise lost to the damper.
      float speed = r->bike.speed;
      float recovery = .42f + .28f * ease(a->full, HAND_HOLD, 66);
      r->bike.speed = fminf(speed + 1.6f, sqrtf(speed * speed + recovery * impact * impact));
      a->stage = HAND_DONE;
      ++a->landed;
      if (a->full > a->best)
        a->best = a->full;
      return true;
    }
    a->stage = HAND_LATE;
  }
  if (a->stage == HAND_LATE) {
    r->bike.speed *= .927f;
    r->forkVelocity += .81f;
  }
  return false;
}
