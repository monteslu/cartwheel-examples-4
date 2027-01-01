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
      while (r.phase == RACING && r.tick < 45000) {
        float old = r.s;
        r.crouch = tuck;
        advance(&r, 0, true, false, false);
        assert(isfinite(r.bike.pitch) && isfinite(r.guide.height));
        assert(r.s > old && r.bike.speed > 0 && r.bike.speed < 35);
        assert(r.rival > r.s && r.guide.height >= 0 && r.height >= 0);
        assert(r.bike.airTicks < 211 && r.height < 8);
        recordCrossing(&line, &r);
      }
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
}
