// Both wheels cross the stream at the beginning of the run. Time a
// manual on each steering setting, then vary the launch, release, line
// and braking independently. Test actual approaches rather than writing
// directly to the bike's pose.
enum { SKIM_OK, SKIM_ROLL, SKIM_AIR, SKIM_HOLD, SKIM_EARLY_DROP, SKIM_BRAKE, SKIM_CRASH };
static Ride wetRide(bool direct, int attempt, int offset) {
  Ride r;
  reset(&r, CROWNLINE, true);
  startTrail(&r);
  r.direct = direct;
  int delta = direct ? 38 : 0;
  int launch = 1033 + delta + offset, release = 1085 + delta;
  if (attempt == SKIM_AIR)
    launch += 36;
  if (attempt == SKIM_HOLD)
    release += 69;
  if (attempt == SKIM_EARLY_DROP)
    release -= 29;
  if (attempt == SKIM_ROLL)
    launch = 2222;
  int steps = 0;
  for (int i = 1; i < 1260; i++) {
    r.holdJump = i >= launch && i <= release;
    bool lock = attempt == SKIM_BRAKE && r.skim.wet >= 1;
    bool crash = attempt == SKIM_CRASH && i > 986;
    if (attempt == SKIM_OK && i == launch) {
      assert(ticksToFord(&r) > SKIM_LATE);
      assert(ticksToFord(&r) < SKIM_EARLY);
    }
    advance(&r, crash ? -1 : 0, true, lock, i == launch);
    if (r.phase != RACING)
      break;
    if (r.skim.state == FORD_MANUAL) {
      assert(r.rear && !r.bike.airTicks && r.frontLift >= .18f);
      ++steps;
    }
    if (r.skim.state == FORD_SCORED) {
      assert(steps >= 6 && r.skim.wet >= 4);
      assert(!r.rear && !r.overBalance && !r.frontLift);
      assert(r.skim.notice == SKIM_REPORT && r.setDown == MANUAL_NOTICE);
      assert(r.skim.speed > 18 && r.skim.gain > 1.21f);
      return r;
    }
  }
  return r;
}
static void checkSkim(void) {
  RecordBook record = {0};
  assert(sizeof record == 6144);
  for (int d = 0; d < 2; d++) {
    for (int offset = -6; offset <= 10; offset += 4) {
      Ride bike = wetRide(d, SKIM_OK, offset);
      assert(bike.skim.state == FORD_SCORED);
    }
    Ride r = wetRide(d, SKIM_OK, 0);
    assert(r.skim.state == FORD_SCORED);
    assert(skimRecord(&record, &r) == 0);
    r.practice = 1;
    assert(!storeSkim(&record, &r));
    r.practice = 0;
    r.jump.id = 1;
    assert(!storeSkim(&record, &r));
    r.jump.id = 0;
    assert(storeSkim(&record, &r));
    assert(!storeSkim(&record, &r));
    int best = d ? 694 : 713;
    assert(skimRecord(&record, &r) == best);
    r.skim.speed -= 1;
    assert(!storeSkim(&record, &r));
    assert(storeManual(&record, &r));
    assert(skimRecord(&record, &r) == best);
    for (int a = SKIM_ROLL; a <= SKIM_CRASH; a++) {
      Ride miss = wetRide(d, a, 0);
      assert(miss.skim.state != FORD_SCORED && miss.skim.gain == 0);
      assert(!storeSkim(&record, &miss));
      if (a == SKIM_CRASH)
        assert(miss.phase == FALL);
    }
  }
  // Ghost recording, bank transfers, slides and every mode's existing
  // personal best must remain independent of the new timing words.
  Recording ghost = {0};
  Ride race = {.route = NARROWS, .phase = FIRST, .tick = 13010};
  assert(storeRace(&record, &ghost, &race));
  for (int k = 0; k < ROUTES; k++)
    for (int d = 0; d < 2; d++) {
      Ride ride = {.route = k, .direct = d};
      assert(skimRecord(&record, &ride) == (k == CROWNLINE ? (d ? 694 : 713) : 0));
      assert(transferRecord(&record, &ride) == 0);
      assert(slideRecord(&record, &ride) == 0);
    }
  puts("Skim: dry front, rear exit, both steering records, 12 failed approaches, legacy ghost");
}
