// Find a piece of open dirt on each route. The same approach must
// allow a countersteer or a missed catch in either steering setting.
static Ride slideEntry(int k, bool direct) {
  Ride r;
  reset(&r, k, true);
  startTrail(&r);
  for (int i = 0; i < 3300; i++) {
    advance(&r, 0, true, false, false);
    if (r.bike.speed < 11 || r.bike.airTicks || r.height)
      continue;
    Ride turn = r;
    turn.direct = direct;
    for (int j = 0; j < 22; j++)
      advance(&turn, bankSide(k), true, true, false);
    if (turn.phase == RACING && turn.driftCatch == SLIDE_CATCH && turn.skidRun > 2.5f && turn.bike.speed > 7)
      return turn;
  }
  assert(0);
  return r;
}
static void checkSlides(void) {
  RecordBook book = {0};
  for (int k = 0; k < ROUTES; k++) {
    int side = bankSide(k);
    for (int direct = 0; direct < 2; direct++) {
      Ride r = slideEntry(k, direct), miss = r, hop = r, stop = r;
      float distance = r.skidRun;
      assert(!r.drifts && !r.skidCount && !r.skidTime);
      advance(&r, -side, true, false, false);
      assert(r.phase == RACING && r.drifts == 1 && r.skidTime == SLIDE_LINK && r.skidCount == 1 &&
             r.skidChain == distance);
      r.practice = 1;
      assert(!storeSlide(&book, &r));
      r.practice = 0;
      assert(slideRecord(&book, &r) == 0 && storeSlide(&book, &r) && !storeSlide(&book, &r));
      assert(slideRecord(&book, &r) == (int)roundf(10 * distance));
      for (int i = 0; i < SLIDE_CATCH + 1; i++)
        advance(&miss, 0, true, false, false);
      advance(&miss, -side, true, false, false);
      assert(!miss.drifts && !miss.driftCatch && !storeSlide(&book, &miss));
      advance(&hop, -side, true, false, true);
      assert(!hop.drifts && !hop.drift && !hop.driftCatch);
      // Staying on the lever brings the bike to a standstill,
      // even if the rider started on a fast sloping bank.
      stop.direct = 0;
      for (int i = 0; i < 560; i++)
        advance(&stop, side, true, true, false);
      assert(stop.phase == RACING && stop.bike.speed < .01f && !stop.drifts && !stop.driftCatch);
    }
    // An old race ghost must never wipe either slide distance, and
    // a saved distance must never become a flip in a ghost replay.
    Ride race;
    reset(&race, k, true);
    race.phase = FIRST;
    race.tick = length(k) / STEP_M;
    Recording line = {.count = race.tick, .last = race.tick};
    for (int i = 0; i < race.tick; i++)
      line.sample[i] = 1;
    line.flips[1] = 0x296a;
    int last = length(k) / 45;
    line.flips[60] = 0x296b;
    line.flips[last] = 0x296b;
    book.flips[k][0] = 122;
    book.flips[k][61] = 235;
    book.flips[k][62] = 91;
    book.flips[k][63] = 89;
    GhostLap lap;
    assert(storeRace(&book, &line, &race) && readLap(&lap, &book, k));
    assert(!lap.flips[0] && !lap.flips[61] && lap.flips[1] == 0x296a && lap.flips[last] == 0x296b);
    // Gate 60 exists only on Saint Vertigo. Shorter routes reserve
    // this part of the save for the jump board.
    if (last < 60)
      assert(!lap.flips[60]);
    assert(slideRecord(&book, &race) == 122 && manualRecord(&book, &race) == 91);
    race.direct = 1;
    assert(slideRecord(&book, &race) == 235 && manualRecord(&book, &race) == 89);
  }
  // Three variations of the same second slide. Reverse the turn in
  // time, repeat the first turn or start a fresh line after the timeout.
  Ride turn = slideEntry(CROWNLINE, false);
  for (int mode = 0; mode < 3; mode++) {
    Ride r = turn;
    r.skidTime = mode == 2 ? 1 : 3;
    r.skidSide = mode == 1 ? 1 : -1;
    r.skidCount = 1;
    r.skidChain = 7;
    advance(&r, -1, true, false, false);
    assert(r.skidCount == (mode == 0 ? 2 : 1));
    assert(fabsf(r.skidChain - turn.skidRun - (mode == 0 ? 7 : 0)) < .001f);
  }
}
