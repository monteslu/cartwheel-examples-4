// The trail crosses the stations where the race has washouts. Its
// odometer and brakes operate in world metres, including on headwalls.
static void checkTrail(void) {
  RecordBook book = {0};
  for (int k = 0; k < ROUTES; ++k) {
    Ride r;
    book.best[recordIndex(k, RACE_MODE)] = 3393;
    RecordBook before = book;
    for (int tuck = 0; tuck <= 1; ++tuck) {
      reset(&r, k, true);
      startTrail(&r);
      Recording line = {0};
      int lips = 0;
      while (r.phase == RACING && r.tick < 45000) {
        float old = r.s;
        int air = r.bike.airTicks, span = r.bike.span;
        int guide = r.guide.airTicks, flight = r.guide.span;
        r.crouch = tuck;
        advance(&r, 0, true, false, false);
        // The change of view after a landing must stay inside the
        // travel available to the rider's arms, even on the headwalls.
        assert(fabsf(r.shoulders.forward.shift) <= .16f && fabsf(r.shoulders.forward.rate) < 3);
        assert(fabsf(r.shoulders.across.shift) <= .094f && fabsf(r.shoulders.across.rate) < 2);
        assert(fabsf(r.shoulders.down.shift) <= .103f && fabsf(r.shoulders.down.rate) < 3);
        if (air)
          assert(r.bike.airTicks == (air + 1 == span ? 0 : air + 1));
        if (guide)
          assert(r.guide.airTicks == (guide + 1 == flight ? 0 : guide + 1));
        if (k == CROWNLINE && r.rival > 520 && r.rival < 565) {
          if (r.guide.airTicks == 1) {
            const float crests[] = {tuck ? 523.5f : 526.2f, 534.8f, 554.9f};
            assert(lips < 3 && fabsf(r.rival - crests[lips]) < .26f);
            assert(r.guide.span > 40 && r.guide.span < 106);
            ++lips;
          }
          assert(courseRun(k, r.rival) - courseRun(k, r.s) > 3);
        }
        assert(isfinite(r.bike.pitch) && isfinite(r.guide.height));
        assert(r.s > old && r.bike.speed > 0 && r.bike.speed < 35);
        assert(r.rival > r.s && r.guide.height >= 0 && r.height >= 0);
        assert(r.bike.airTicks < 211 && r.height < 8);
        recordCrossing(&line, &r);
      }
      assert(lips == (k == CROWNLINE ? 3 : 0));
      assert(r.phase == FIRST && !r.missedGap && r.trail && r.s >= length(k));
      assert(!r.gates && !r.cleared && !line.count && r.fastest > 16);
      r.practice = 1;
      assert(!storeTrail(&book, &r));
      r.practice = 0;
      assert(!storeRace(&book, &line, &r) && !storeRound(&book, &r) && !storeCopy(&book, &r) &&
             !storeSprint(&book, &r));
      if (tuck)
        assert(book.trail[k] > r.tick);
      assert(storeTrail(&book, &r) && book.trail[k] == r.tick && !storeTrail(&book, &r));
      assert(memcmp(&before, &book, offsetof(RecordBook, trail)) == 0);
    }
    // Stop part way down a steep pitch and check both that the guide
    // stops and that the player can set off again in a low gear.
    reset(&r, k, true);
    startTrail(&r);
    for (int i = 0; i < 180; ++i)
      advance(&r, 0, true, false, false);
    for (int i = 0; i < 751; ++i)
      advance(&r, 0, false, true, false);
    assert(!r.bike.speed && !r.speed && r.guide.speed < .03f && r.rival > r.s);
    float stopped = r.s;
    for (int j = 0; j < 90; ++j)
      advance(&r, 0, true, false, false);
    assert(r.s > stopped + .2f);
    // Pull away after the guide has waited at the lookout. Include
    // both camera stops on the steep face above the railway junction.
    for (int stop = 0; stop < (k == CROWNLINE ? 4 : 2); ++stop) {
      const int until[] = {815, 2927, 5160, 5340};
      reset(&r, k, true);
      startTrail(&r);
      for (int tick = 0; tick < until[stop]; ++tick)
        advance(&r, 0, true, false, false);
      for (int tick = 0; tick < 700; ++tick)
        advance(&r, 0, false, true, false);
      assert(!r.bike.speed);
      for (int tick = 0; tick < 345; ++tick) {
        advance(&r, 0, true, false, false);
        float run = courseRun(k, r.rival) - courseRun(k, r.s);
        float rise = elevation(k, r.rival) - elevation(k, r.s);
        assert(run > 0 && hypotf(run, rise) > 3);
      }
    }
    // The upper bank is rideable and the exposed edge is still fatal.
    reset(&r, k, true);
    startTrail(&r);
    for (int i = 0; i < 69; ++i)
      advance(&r, bankSide(k), true, false, false);
    assert(r.phase == RACING && r.bankHeight > .13f);
    for (int i = 0; i < 96; ++i)
      advance(&r, 0, true, false, false);
    assert(r.phase == RACING && fabsf(r.x) < .5f);
    for (int i = 0; i < 163 && r.phase == RACING; ++i)
      advance(&r, -bankSide(k), true, false, false);
    assert(r.phase == FALL && !r.missedGap);
  }
  Ride r;
  reset(&r, CROWNLINE, true);
  startTrail(&r);
  for (int i = 0; i < 110; i++)
    advance(&r, 0, true, false, false);
  advance(&r, 0, true, false, true);
  assert(r.height > 0 && r.lift > 0);
  pump(&r);
  assert(!r.pumpReady);
  while (r.height > 0 && r.lift > 0)
    advance(&r, 0, true, false, false);
  pump(&r);
  while (r.height > 0)
    advance(&r, 0, true, false, false);
  assert(r.pumped && r.pumps == 1 && r.jumps == 1 && r.longestJump > 1.8f);

  // Catching a whip should not move the wheels sideways in mid-air.
  // A late release loses speed and gives up the pump on this landing.
  float clean = 0, high = 0;
  for (int late = 0; late <= 1; late++) {
    reset(&r, CROWNLINE, true);
    startTrail(&r);
    for (int tick = 1; tick <= 560; tick++) {
      bool swing = tick >= 467 && (late || tick <= 501);
      if (tick == 532)
        pump(&r);
      advance(&r, swing ? -1 : 0, true, swing, tick == 447);
      assert(r.phase == RACING && fabsf(r.x) < .01f);
      high = fmaxf(high, r.guide.height);
      if (tick == 447)
        assert(r.bike.span == 114 && r.guide.span > 125);
      // Stay within sight over the lip and leave space to spot the landing.
      if (tick == 494 || tick == 516) {
        float run = courseRun(CROWNLINE, r.rival) - courseRun(CROWNLINE, r.s);
        float height = elevation(CROWNLINE, r.rival) - elevation(CROWNLINE, r.s) + r.guide.height - r.height;
        assert(run > 4 && hypotf(run, height) < 8.5f && r.guide.airTicks);
      }
      if (tick == 501)
        assert(r.kick < -.93f && r.height > 2);
    }
    assert(!r.height && r.lastJump > 17 && r.lastJump < 18 && high > 4);
    if (late) {
      assert(!r.whips && !r.pumps && r.sideways && r.bike.speed < clean * .81f);
    } else {
      assert(r.whips == 1 && r.pumps == 1 && !r.sideways);
      clean = r.bike.speed;
    }
  }

  // A continuous line can link every sizeable landing on the course.
  // Do not let a fast time replace the streak or vice versa.
  reset(&r, CROWNLINE, true);
  startTrail(&r);
  while (r.phase == RACING && r.tick < 16000) {
    int air = r.bike.airTicks, left = r.bike.span - air;
    bool swing = air >= 6 && r.bike.span >= 54 && air < r.bike.span / 2;
    if (air && left == 11 && r.lift < 0 && r.bike.span >= TRICK_FLIGHT)
      pump(&r);
    advance(&r, swing, true, swing, false);
    assert(r.rival > r.s && r.guide.height < 7 && r.height < 6);
  }
  assert(r.phase == FIRST && r.jumps >= 25 && r.pumps >= 23 && r.whips >= 14);
  assert(r.streak == r.longest && r.longest >= 23 && r.longest <= r.pumps);
  int fast = book.trail[CROWNLINE];
  r.practice = 1;
  assert(!storeTrailStreak(&book, &r));
  r.practice = 0;
  assert(storeTrailStreak(&book, &r) && !storeTrailStreak(&book, &r));
  assert(!storeTrail(&book, &r) && book.trail[CROWNLINE] == fast);
  r.tick = fast - 1;
  int best = r.longest;
  r.longest = 2;
  assert(storeTrail(&book, &r) && !storeTrailStreak(&book, &r));
  assert(book.trailStreak[CROWNLINE] == best);

  reset(&r, CROWNLINE, true);
  startTrail(&r);
  for (int i = 0; i < 1080; ++i)
    demoStep(&r);
  assert(r.phase == RACING && r.tick == 1080 && r.whips == 1 && r.pumps == 1);
}
