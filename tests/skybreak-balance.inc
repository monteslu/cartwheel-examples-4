// Hold through rear contact, briefly release to stay over the axle,
// then let the fork load. Repeated presses must never cause another hop.
static Ride rideManual(int k, bool direct, int hop, int hold, int feather, bool brake) {
  Ride r;
  reset(&r, k, true);
  startTrail(&r);
  r.direct = direct;
  int first = 0;
  for (int t = 1; t < hop + 330 && r.phase == RACING; t++) {
    int since = t - first - hold;
    bool squeeze = t >= hop && (!first || since < 0 || (since < feather && since % 12 >= 4));
    bool tapped = squeeze && !r.holdJump;
    r.holdJump = squeeze;
    int air = r.bike.airTicks;
    advance(&r, 0, true, brake && first && t == first + 14, tapped);
    assert(r.frontLift >= 0 && r.frontLift <= 1);
    if (r.rear && !first) {
      first = t;
      assert(air > 0 && !r.bike.airTicks && r.frontLift > .17f);
    }
    if (r.setDown == MANUAL_NOTICE) {
      assert(first && r.manuals == 1 && !r.rear && !r.frontLift);
      assert(!r.overBalance && r.forkVelocity > 0);
      return r;
    }
    if (r.washout)
      break;
  }
  return r;
}
static void checkBalance(void) {
  assert(sizeof(RecordBook) == 6144);
  RecordBook book = {0};
  book.jerseys = 0x1555555u;
  for (int k = 0; k < ROUTES; k++) {
    book.flips[k][1] = 0x2564;
    book.trail[k] = 11789;
    book.trailStreak[k] = 13;
    book.direct[k] = (11u << DIRECT_BITS) + 12034;
    assert((length(k) + 22) / 45 < FLIP_STAMPS);
    for (int manual = 0; manual < 2; manual++) {
      Ride r = rideManual(k, manual, 89, 28, 0, false);
      assert(r.manuals == 1 && r.lastManual > 9 && r.bestManual == r.lastManual);
      assert(manualRecord(&book, &r) == 0);
      r.practice = 1;
      assert(!storeManual(&book, &r));
      r.practice = 0;
      assert(storeManual(&book, &r) && !storeManual(&book, &r));
      assert(manualRecord(&book, &r) == (int)roundf(10 * r.lastManual));
      assert(book.flips[k][1] == 0x2564 && book.jerseys == 0x1555555u);
      assert(trailTime(&book, &r) == (manual ? 12034 : 11789));
      assert(trailRecord(&book, &r) == (manual ? 11 : 13));
      assert(!rideManual(k, manual, 89, 2, 0, false).manuals);
      assert(!rideManual(k, manual, 89, 28, 0, true).manuals);
    }
    // Replace the whole racing line on the same mountain. Preserve
    // both records. No distance should be decoded as an upside-down bike.
    Ride race;
    reset(&race, k, true);
    race.phase = FIRST;
    race.tick = length(k) / STEP_M;
    int a = manualRecord(&book, &race);
    race.direct = 1;
    int b = manualRecord(&book, &race);
    race.direct = 0;
    Recording line = {.count = race.tick, .last = race.tick};
    for (int i = 0; i < race.tick; i++)
      line.sample[i] = 1;
    line.flips[1] = 0x2361;
    GhostLap lap;
    assert(storeRace(&book, &line, &race));
    assert(readLap(&lap, &book, k));
    assert(manualRecord(&book, &race) == a);
    race.direct = 1;
    assert(manualRecord(&book, &race) == b);
    assert(lap.flips[1] == 0x2361 && !lap.flips[62] && !lap.flips[63]);
  }
  Ride good = rideManual(CROWNLINE, false, 447, 35, 0, false);
  Ride longRide = rideManual(CROWNLINE, false, 447, 34, 96, false);
  Ride high = rideManual(CROWNLINE, false, 447, 132, 0, false);
  assert(good.bestManual > 14 && good.bestManual < 16);
  assert(good.jumps == 2 && longRide.jumps == good.jumps && longRide.bestManual > 3 * good.bestManual);
  assert(high.washout && high.overBalance && !high.manuals);
  assert(storeManual(&book, &good) && storeManual(&book, &longRide));
  assert(!storeManual(&book, &good) && !storeManual(&book, &high));
}
