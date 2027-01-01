// The full romdev run is also possible on the rules alone.
static Ride sweepRide(void) {
  Ride r;
  reset(&r, CROWNLINE, true);
  startTrail(&r);
  for (int t = 1; t <= 2064; t++) {
    bool press = (t > 446 && t <= 450) || (t > 531 && t <= 593) ||
                 (t > 593 && t <= 689 && (t - 594) % 12 >= 4) || (t > 1194 && t <= 1197);
    bool load = (t > 531 && t <= 557) || (t > 1269 && t <= 1316) || t > 1354;
    int steer = (t > 463 && t <= 502) || (t > 888 && t <= 911) || (t > 923 && t <= 964) ||
                        (t > 1151 && t <= 1194) || (t > 1850 && t <= 1873)
                    ? -1
                : (t > 806 && t <= 888) || (t > 964 && t <= 989) || (t > 1212 && t <= 1246) ? 1
                                                                                            : 0;
    bool brake =
        (t > 463 && t <= 502) || (t > 850 && t <= 888) || (t > 923 && t <= 964) || (t > 1212 && t <= 1246);
    if (t == 1351)
      assert(challenge(&r));
    if (load && !r.crouch)
      pump(&r);
    bool jump = press && !r.holdJump;
    r.holdJump = press;
    r.crouch = load;
    advance(&r, steer, true, brake, jump);
    assert(r.phase == RACING);
    int n = t < 560 ? 0 : t < 721 ? 2 : t < 889 ? 3 : t < 907 ? 4 : t < 1986 ? 5 : 6;
    assert(r.sweep.count == n && r.sweep.best == n);
    if (t == 866)
      assert(r.bankHeight > .83f && r.sweep.bank);
    if (t == 889)
      assert(r.sweep.active == 23);
    if (t == 969)
      assert(r.drifts == 2 && r.sweep.left[SWEEP_SLIDE] == SWEEP_SPAN - 4);
    if (t == 1986)
      assert(r.sweep.active == 63 && r.sweep.notice == SWEEP_NOTICE);
  }
  assert(r.sweep.notice == 102 && r.duel.wins == 1);
  return r;
}
static void checkSweep(void) {
  Ride winner = sweepRide(), r = winner;
  assert(sizeof(RecordBook) == 6144);
  // The manual is oldest, then the bank. Holding the brake stops
  // the bike but does not stop either timer.
  for (int i = 0; i < SWEEP_SPAN; i++) {
    int left = r.sweep.left[SWEEP_MANUAL];
    advance(&r, 0, false, true, false);
    assert(r.sweep.best == 6);
    if (left == 1)
      assert(r.sweep.active == 59 && r.sweep.count == 5);
  }
  assert(!r.sweep.count && !r.sweep.active && !r.sweep.notice);
  // Every release slot used by this feature is disjoint from the
  // last ghost gate, including copies of a complete 2700 m race.
  RecordBook book = {0};
  for (int k = 0; k < ROUTES; k++) {
    int n = length(k) / STEP_M;
    Recording line = {.count = n, .last = n * 8};
    for (int i = 0; i < n; i++)
      line.sample[i] = 8 | (34 << 7);
    line.tricks[TRICK_BYTES - 1] = 3;
    Ride lap = {.phase = FIRST, .route = k, .tick = n * 8};
    assert(storeRace(&book, &line, &lap));
    for (int direct = 0; direct <= 1; direct++) {
      Ride bike = winner;
      bike.route = k;
      bike.direct = direct;
      assert(sweepRecord(&book, &bike) == 0);
      bike.practice = 1;
      assert(!storeSweep(&book, &bike));
      bike.practice = 0;
      bike.phase = FALL;
      assert(!storeSweep(&book, &bike));
      bike.phase = RACING;
      for (int i = 1; i <= 6 - direct; i++) {
        bike.sweep.count = i;
        assert(storeSweep(&book, &bike));
        assert(!storeSweep(&book, &bike));
        assert(sweepRecord(&book, &bike) == i);
      }
      bike.sweep.count = 1;
      assert(!storeSweep(&book, &bike));
    }
    GhostLap saved = {0};
    assert(readLap(&saved, &book, k));
    assert(!memcmp(saved.tricks, line.tricks, sizeof saved.tricks));
    line.sample[0]--;
    line.last = --lap.tick;
    line.tricks[TRICK_BYTES - 1] = 1;
    assert(storeRace(&book, &line, &lap));
    assert(readLap(&saved, &book, k) && saved.tricks[SWEEP_ROW] == 1);
    assert(sweepRecord(&book, &lap) == 6);
    lap.direct = 1;
    assert(sweepRecord(&book, &lap) == 5);
    for (int d = 0; d < 2; d++) {
      Ride edgeRun = winner;
      edgeRun.route = k;
      edgeRun.direct = d;
      edgeRun.x = -bankSide(k) * 9;
      advance(&edgeRun, 0, true, false, false);
      assert(edgeRun.phase == FALL && !edgeRun.sweep.active && !edgeRun.sweep.count &&
             edgeRun.sweep.best == 6);
      reset(&edgeRun, k, true);
      assert(!edgeRun.sweep.best && !edgeRun.sweep.bank);
    }
  }
}
