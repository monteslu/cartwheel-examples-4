// Start all attempts from the same real lip and judge the button
// against the cue that was visible before advance(). A good catch
// changes the exit speed, never the jump arc or its landing tick.
static void compareCatches(bool direct) {
  Ride r;
  startFourCross(&r, true);
  r.direct = direct;
  for (int t = 0; t < 500 && !canLetGo(&r); ++t) {
    r.crouch = !r.bike.airTicks;
    advance(&r, 0, true, false, false);
  }
  assert(canLetGo(&r) && canBrakeTap(&r) && r.bike.span > 100);
  Ride locked = r;
  locked.hands.held = 1;
  advance(&locked, 0, true, true, false);
  assert(locked.tap.stage == TIP_SQUEEZE && !locked.hands.stage && !canLetGo(&locked));
  locked = r;
  locked.x = -dropRim(&r, r.bike.touchdown) + 1;
  locked.slide = -2;
  assert(!canLetGo(&locked));
  locked.slide = 2;
  assert(canLetGo(&locked));
  locked = r;
  locked.bike.touchdown = raceLine(&r);
  assert(!canLetGo(&locked));
  locked = r;
  locked.scope = 1;
  assert(!canLetGo(&locked));
  locked = r;
  locked.river.open = 0;
  assert(!canLetGo(&locked));
  locked = r;
  locked.hands.blocked = locked.hands.held = 1;
  advance(&locked, 0, true, false, false);
  assert(!canLetGo(&locked));
  locked.hands.held = 0;
  advance(&locked, 0, true, false, false);
  assert(canLetGo(&locked));

  enum { COAST, BRIEF, EARLY, FIRST_GREEN, LAST_GREEN, LATE, MISSED, BRAKED, ATTEMPTS };
  Ride race[ATTEMPTS];
  for (int i = 0; i < ATTEMPTS; ++i)
    race[i] = r;
  int window = 0;
  Ride rewind = r;
  for (int tick = 0; race[0].bike.airTicks; ++tick) {
    assert(tick < 300);
    int left = race[0].bike.span - race[0].bike.airTicks;
    if (canCatch(&race[LAST_GREEN]))
      ++window;
    const bool held[ATTEMPTS] = {false, tick < 7, left > HAND_FIRST + 1, left > HAND_FIRST,
                                 left > HAND_LAST, left >= HAND_LAST, true, left > HAND_FIRST};
    for (int i = 0; i < ATTEMPTS; ++i) {
      Ride *q = &race[i];
      q->hands.held = held[i];
      bool brake = i == BRAKED && left == HAND_FIRST;
      if (q->hands.reach) {
        pump(q);
        assert(!q->pumpReady && !canBrakeTap(q) && !startTrailFlip(q, 1));
      }
      advance(q, 0, true, brake, false);
      assert(q->phase == RACING && q->bike.airTicks == race[0].bike.airTicks);
      assert(q->s == race[0].s && q->height == race[0].height);
      assert(q->hands.reach >= 0 && q->hands.reach <= 1 && !q->tap.stage);
      if (q->bike.airTicks)
        assert(q->bike.speed == race[0].bike.speed);
    }
    if (left == HAND_FIRST + 1)
      rewind = race[FIRST_GREEN];
  }
  assert(window == HAND_FIRST - HAND_LAST + 1);
  assert(canCatch(&rewind));
  const int stages[] = {HAND_IDLE, HAND_EARLY, HAND_EARLY, HAND_DONE,
                        HAND_DONE, HAND_LATE, HAND_LATE, HAND_EARLY};
  for (int i = 0; i < ATTEMPTS; ++i) {
    const Ride *q = &race[i];
    assert(q->hands.stage == stages[i] && !q->hands.reach);
    assert(q->hands.landed == (stages[i] == HAND_DONE));
    if (q->hands.landed) {
      assert(q->hands.best == q->hands.full && q->hands.best >= HAND_HOLD);
      assert(q->bike.speed > race[0].bike.speed && q->bike.speed <= race[0].bike.speed + 1.601f);
    } else {
      assert(!q->hands.best);
      if (stages[i] == HAND_LATE)
        assert(q->bike.speed < race[0].bike.speed);
      else
        assert(q->bike.speed == race[0].bike.speed);
    }
  }
  assert(race[LAST_GREEN].hands.best - race[FIRST_GREEN].hands.best == window - 1);
  // Return to the first green frame and choose a different scoring release.
  while (rewind.bike.airTicks) {
    rewind.hands.held = rewind.bike.span - rewind.bike.airTicks > HAND_LAST;
    advance(&rewind, 0, true, false, false);
  }
  assert(rewind.tick == race[0].tick && rewind.hands.best == race[LAST_GREEN].hands.best);
  assert(rewind.bike.speed == race[LAST_GREEN].bike.speed && rewind.hands.landed == 1);
}

// Take the long jumps hands free. Catch late, then make a separate
// downward stroke after the gloves return to pump the landing.
static Ride rideHands(bool upper, bool direct, int cadence, bool print) {
  Ride r;
  startFourCross(&r, upper);
  r.direct = direct;
  int steer = 0, before = 0;
  while (r.phase == RACING) {
    int t = r.tick;
    assert(t < 3600);
    if (!(t % cadence)) {
      float delta = ridgeApex(r.s + .39f * r.speed) - r.x - .24f * r.slide;
      steer = delta > .66f ? 1 : delta < -.66f ? -1 : 0;
    }
    int air = r.bike.airTicks, left = r.bike.span - air;
    bool down = !(air > 2 && r.bike.span >= 79 && left > 7);
    bool reach = r.bike.span >= 103 && (canLetGo(&r) || r.hands.stage == HAND_AWAY) && left > 26;
    if (print && (!t || steer != before || reach != !!r.hands.held || down != !!r.crouch))
      printf("%d %d %d %d %d %d\n", upper, direct, t, steer, down, reach);
    if (down && !r.crouch)
      pump(&r);
    before = steer;
    r.crouch = down;
    r.hands.held = reach;
    advance(&r, steer, true, false, false);
  }
  return r;
}

static void checkCatches(bool print) {
  for (int direct = 0; direct <= 1; ++direct) {
    compareCatches(direct);
    Ride upper = rideHands(true, direct, 10, print);
    Ride lower = rideHands(false, direct, direct ? 10 : 12, print);
    assert(upper.phase == FIRST && upper.four.gains >= 3 && upper.hands.landed == 2);
    assert(lower.phase == FIRST && lower.four.gains >= 3 && lower.hands.landed == 3);
    assert(!upper.tap.landed && !lower.tap.landed && upper.pumps >= 2 && lower.pumps >= 3);
  }
}
