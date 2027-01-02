// Use exactly the same line with the brake off, held too briefly,
// held too long, timed correctly or pulled again after the release.
// All five arcs must reach contact on the same tick. Only a clean
// release may convert part of the impact into forward travel.
static void compareTaps(bool direct) {
  Ride r;
  startBowl(&r);
  r.direct = direct;
  for (int t = 0; t < 500 && !canBrakeTap(&r); ++t) {
    r.crouch = !r.bike.airTicks;
    advance(&r, 0, true, false, false);
  }
  assert(canBrakeTap(&r) && r.bike.span > 110);
  const int stages[] = {TIP_FREE, TIP_EARLY, TIP_LATE, TIP_DONE, TIP_CANCEL};
  Ride test[5] = {r, r, r, r, r};
  bool locked = false, lifted = false;
  float lastAir = 0;
  for (int t = 0; test[0].bike.airTicks; ++t) {
    assert(t < 300);
    lastAir = test[3].shoulders.down.shift;
    bool squeeze[] = {false, t < 4, t < 65, t < 23, t < 23 || t == 31};
    for (int i = 0; i < 5; ++i) {
      Ride *q = test + i;
      advance(q, 0, true, squeeze[i], false);
      assert(q->phase == RACING && q->bike.airTicks == test[0].bike.airTicks);
      assert(q->s == test[0].s && q->height == test[0].height);
      assert(q->tap.lock >= 0 && q->tap.lock <= 1 && q->tap.pitch >= 0 && q->tap.pitch < .28f);
      if (q->bike.airTicks)
        assert(q->bike.speed == test[0].bike.speed);
    }
    locked |= test[3].tap.lock == 1;
    lifted |= test[3].tap.pitch > .11f;
  }
  assert(locked && lifted);
  Ride saved = test[3], branch = saved;
  float low = saved.shoulders.down.shift;
  int bottom = 0;
  for (int i = 0; i < 26; ++i) {
    advance(&branch, 0, true, false, false);
    if (branch.shoulders.down.shift > low) {
      bottom = i + 1;
      low = branch.shoulders.down.shift;
    }
  }
  assert(lastAir < saved.shoulders.down.shift && saved.shoulders.down.shift < low);
  assert(low - lastAir > .032f && bottom >= 2 && bottom <= 10);
  assert(branch.shoulders.down.shift < low);
  for (int i = 0; i < 26; ++i)
    advance(&saved, 0, true, false, false);
  assert(saved.shoulders.down.shift == branch.shoulders.down.shift);
  assert(saved.shoulders.forward.shift == branch.shoulders.forward.shift);
  assert(saved.shoulders.across.shift == branch.shoulders.across.shift);
  float base = test[0].bike.speed;
  for (int i = 0; i < 5; ++i) {
    Ride *q = test + i;
    assert(q->tap.stage == stages[i] && q->tap.landed == (i == 3));
    assert(q->tap.lock == 0 && q->tap.pitch == 0);
    if (i == 3) {
      assert(q->bike.speed > base && q->bike.speed <= base + 1.081f);
      assert(q->bike.speed < hypotf(base, q->contactSpeed));
    } else
      assert(q->bike.speed == base);
  }
  advance(&r, 1, true, true, false);
  assert(r.tap.stage == TIP_FREE && r.kick > 0);
  r.river.open = 0;
  assert(!canBrakeTap(&r));
}

static void runTaps(bool upper, bool direct, bool print) {
  Ride r;
  if (upper)
    startBowl(&r);
  else
    startRidge(&r);
  r.direct = direct;
  int axis = 0, before = 0;
  bool pulled = false;
  while (r.phase == RACING) {
    int t = r.tick;
    assert(t < 1800);
    if (!(t % 36)) {
      float delta = ridgeApex(r.s + .39f * r.speed) - r.x - .24f * r.slide;
      axis = delta > .66f ? 1 : delta < -.66f ? -1 : 0;
    }
    int air = r.bike.airTicks, left = r.bike.span - air;
    bool brake = (canBrakeTap(&r) || r.tap.stage == TIP_SQUEEZE) && air >= 45 && r.tap.rotation < .16f;
    int steer = brake ? 0 : axis;
    bool down = !(air > 2 && r.bike.span > 18 && left > 7);
    if (print && (!t || steer != before || brake != pulled || down != !!r.crouch))
      printf("%d %d %d %d %d %d\n", upper, direct, t, steer, down, brake);
    if (down && !r.crouch)
      pump(&r);
    r.crouch = down;
    before = steer;
    pulled = brake;
    advance(&r, steer, true, brake, false);
  }
  assert(r.phase == FIRST && r.river.time && r.river.margin > 2.25f);
  assert(r.pumps == (upper ? 3 : 5) && r.tap.landed == (upper ? 3 : 4));
}
static void checkTaps(bool print) {
  for (int d = 0; d < 2; ++d) {
    compareTaps(d);
    runTaps(true, d, print);
    runTaps(false, d, print);
  }
}
