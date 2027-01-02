// Use the nearest live rider's moving wake. An attempt belongs to one
// board all the way through the pass, even as the group trades places.
static float wakeDistance(const Race *r, int i, float *offset, float *miss) {
  if (inPack(r)) {
    const PackRider *m = r->pack.member + i;
    *offset = r->x - m->x;
    *miss = fabsf(r->x - m->pose.wake);
    return m->s - r->s;
  }
  *offset = r->x - r->rivalX;
  *miss = fabsf(r->x - r->blue.wake);
  return r->rival - r->s;
}
static bool onLine(float d, float offset, float miss) {
  float width = .70f + .046f * d;
  return d > 1.35f && d < 14.5f && miss < width && fabsf(offset) < width + .51f;
}
static void breakAway(Sling *p, int fault) {
  p->phase = WIDE_PASS;
  p->fault = fault;
  p->ticks = p->load = 0;
}
static void slipstream(Race *r, bool pull, bool brake) {
  Sling *p = &r->sling;
  if (solo(r))
    return;
  p->ticks++;
  p->holding = pull ? p->holding + 1 : 0;
  if (!pull)
    p->locked = 0;
  if ((p->phase == CLEAR_PASS && p->ticks >= 78) || (p->phase == WIDE_PASS && p->ticks >= 64))
    p->phase = FREE_AIR;
  if (p->phase == FREE_AIR) {
    p->rider = -1;
    p->gap = 15;
    p->load = p->fault = 0;
    for (int i = 0; i < (inPack(r) ? PACK_RIVALS : 1); i++) {
      if ((r->ko.retired | p->swept) & (1 << i))
        continue;
      float offset, miss, d = wakeDistance(r, i, &offset, &miss);
      if (d >= p->gap || !onLine(d, offset, miss))
        continue;
      p->gap = d;
      p->rider = i;
    }
    if (p->rider < 0 || !pull || p->locked || brake || r->tow < .111f || r->phase != RIDING ||
        r->penalty > .23f)
      return;
    p->ticks = p->bonus = 0;
    p->carve = p->impulse = 0;
    p->phase = IN_WAKE;
  }
  if (p->phase == CLEAR_PASS || p->phase == WIDE_PASS)
    return;
  int bit = 1 << p->rider;
  float offset, miss;
  p->gap = wakeDistance(r, p->rider, &offset, &miss);
  float d = p->gap;
  // Claim the pass when the decks have actually separated. Crossing
  // a finish first counts even if the second board is only a cm back.
  if (p->phase == ALONGSIDE && (d < -.97f || (d <= 0 && r->phase == WON)) &&
      (r->phase == RIDING || r->phase == WON) && r->penalty < .37f) {
    p->ticks = 0;
    p->phase = CLEAR_PASS;
    p->won++;
    p->swept |= bit;
    int old = r->points;
    int reward = p->strength > .88f ? 375 : 250;
    if (r->notice >= 67 && r->event == OVERTAKE) {
      r->points += reward * (r->lines > 5 ? 5 : r->lines);
      r->notice = 75;
      r->event = SLINGSHOT;
    } else
      earn(r, SLINGSHOT, reward);
    p->bonus = r->points - old;
    return;
  }
  if ((brake && p->phase != ALONGSIDE) || r->phase != RIDING || (r->ko.retired & bit) || r->penalty >= .37f) {
    breakAway(p, SLING_STOPPED);
    return;
  }
  if (p->phase == ALONGSIDE) {
    if (p->ticks >= CHASE_TICKS || d > 9.7f)
      breakAway(p, SLING_SLOW_EXIT);
    return;
  }
  if (p->phase == PULL_OUT) {
    // A change of line is essential. Keep the tyres on the road and
    // wait for a real lateral velocity away from the other rider.
    float intent = r->steer;
    if (fabsf(intent) > fabsf(p->carve) * .94f)
      p->carve = intent;
    else
      p->carve *= .94f;
    if (offset * r->vx > .38f && offset * p->carve > .111f && fabsf(offset) >= .73f && d > -.64f && d < 8) {
      p->phase = ALONGSIDE;
      p->side = copysignf(1, offset);
      p->ticks = 0;
      p->impulse = p->driven & bit ? 0 : p->strength;
      p->driven |= bit;
    } else if (p->ticks >= ESCAPE_TICKS || d <= -.64f || d >= 8)
      breakAway(p, SLING_OUT_OF_LINE);
    return;
  }
  if (d < 1.16f) {
    p->locked = pull;
    breakAway(p, SLING_TOO_CLOSE);
    return;
  }
  if (!pull) {
    if (p->phase != IN_RANGE) {
      breakAway(p, SLING_TOO_SOON);
      return;
    }
    p->phase = PULL_OUT;
    p->strength = .55f + .45f * easeIn((6.4f - d) / 3.41f);
    p->ticks = 0;
    return;
  }
  bool centre = onLine(d, offset, miss);
  if (centre && p->load < LOAD_TICKS)
    p->load++;
  if (!centre && p->phase == IN_WAKE)
    p->load -= 2;
  if (p->load < 0 || d > 15 || (p->phase == IN_RANGE && (miss > 1.56f || d > 7.62f))) {
    p->locked = 1;
    breakAway(p, SLING_OUT_OF_LINE);
    return;
  }
  if (p->phase == IN_WAKE && d <= 6.47f && p->load >= LOAD_TICKS) {
    p->phase = IN_RANGE;
    p->entry = d;
    p->ticks = 0;
  }
}
// Hold the small frontal area a moment after leaving shelter. Weight
// transfers to the front foot during the release. The extension has a
// finite impulse and only the first release past each board can use it.
static float driveSling(Race *r, bool brake) {
  Sling *p = &r->sling;
  float fold = !brake && (p->phase == IN_WAKE || p->phase == IN_RANGE) ? p->load / (float)LOAD_TICKS : 0;
  if (brake)
    p->impulse = 0;
  float open = p->phase == ALONGSIDE ? easeIn((87 - p->ticks) / 69.f) * p->impulse : 0;
  p->fold += (fold - p->fold) * .159f;
  p->rush += (open - p->rush) * (open > p->rush ? .134f : .049f);
  float stroke = open * easeIn(p->ticks / 8.f) * easeIn((33 - p->ticks) / 18.f);
  p->launch += (stroke - p->launch) * .213f;
  return stroke * 1.32f;
}
