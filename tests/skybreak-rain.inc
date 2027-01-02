// One controlled move off the flooded line. Steering by hand uses
// a different entry and exit. Both runs cross the same line at speed.
static Ride rainRace(bool direct, bool pass, bool crash) {
  Ride r;
  startRain(&r);
  r.direct = direct;
  assert(r.trail && r.route == CROWNLINE && duelID(&r) == AFTER_RAIN);
  assert(r.river.active && !r.river.wire && r.s == RAIN_START && raceLine(&r) == RAIN_FINISH);
  assert(r.river.margin > -5.3f && r.river.margin < -5.1f);
  int wet = 0;
  float margin = 8;
  for (int t = 0; r.phase == RACING; t++) {
    assert(t < 1800 && r.s < RAIN_FINISH && r.rival < RAIN_FINISH);
    assert(isfinite(r.bike.speed) && r.bike.speed >= 0);
    if (!r.bike.airTicks && rainWater(r.s, r.x) > .36f)
      ++wet;
    if (fabsf(r.duel.gap) < 1.5f && fabsf(r.height - r.guide.height) < 1.5f)
      margin = fminf(margin, fabsf(r.x - r.duel.line));
    float steer = 0;
    if (pass)
      steer = direct ? (t >= 365 && t < 395) : -(t >= 395 && t < 410);
    r.crouch = true;
    advance(&r, crash ? -1 : steer, true, false, false);
  }
  if (pass && !crash) {
    assert(wet > 15 && margin > .72f && margin < 1.5f);
    assert(r.phase == FIRST && r.s == RAIN_FINISH && r.river.time > 24000 && r.river.time < 25000);
    assert(r.river.passes == (direct ? 1 : 3) && r.river.margin > .09f && r.river.margin < .29f);
    assert(r.fastest * 3.6f > 160);
  }
  return r;
}
static void checkRain(void) {
  assert(length(CATHEDRAL) / 45 < RAIN_FIRST);
  RecordBook book, expected;
  memset(&book, 0x3f, sizeof book);
  book.flips[CATHEDRAL][RAIN_FIRST] = book.flips[CATHEDRAL][RAIN_FIRST + 1] = 0;
  expected = book;
  for (int i = 0; i < 4 * (RAIN_FINISH - RAIN_START); i++) {
    float s = RAIN_START + i * .25f;
    Rut bed = rainRut(s);
    assert(bed.depth > 0 && bed.depth <= 1 && fabsf(bed.center) < .25f);
    assert(fabsf(bed.depth - rainWater(s, bed.center)) < 1e-5f);
    assert(rainWater(s, .91f) == 0 && rainWater(s, -.91f) == 0);
  }
  // Hold a stop on saturated clay. Wait for the spray to clear and
  // make sure the low gear can still climb out of the depression.
  Ride stop;
  startRain(&stop);
  for (int t = 0; t < 210; ++t)
    advance(&stop, 0, false, true, false);
  assert(stop.phase == RACING && stop.bike.speed == 0 && stop.river.clay[1] > .1f);
  Ride again = stop;
  for (int t = 0; t < 425; ++t) {
    float mud = stop.river.clay[1];
    advance(&stop, 0, true, false, false);
    assert(stop.river.clay[1] >= mud && stop.river.clay[1] <= 1);
  }
  assert(stop.phase == RACING && stop.s > again.s + 5 && stop.bike.speed > 1);
  for (int t = 0; t < 425; ++t)
    advance(&again, 0, true, false, false);
  assert(stop.s == again.s && stop.bike.speed == again.bike.speed);
  assert(!memcmp(stop.river.clay, again.river.clay, sizeof stop.river.clay));
  assert(!memcmp(stop.river.spray, again.river.spray, sizeof stop.river.spray));
  Ride loss = rainRace(false, false, false);
  assert(loss.phase == SECOND && loss.river.passes == 0 && !storeRiver(&book, &loss));
  for (int direct = 0; direct < 2; ++direct) {
    Ride fail = rainRace(direct, false, true);
    assert(fail.phase == FALL && !storeRiver(&book, &fail));
    Ride win = rainRace(direct, true, false);
    win.practice = 1;
    assert(!duelRecord(&book, direct, AFTER_RAIN) && !storeRiver(&book, &win));
    win.practice = 0;
    assert(storeRiver(&book, &win) && !storeRiver(&book, &win));
    assert(duelRecord(&book, direct, AFTER_RAIN) == win.river.time);
    expected.flips[CATHEDRAL][RAIN_FIRST + direct] = win.river.time;
    assert(!memcmp(&book, &expected, sizeof book));
    printf("After Rain %s %d ms, %d lead change%s, won by %.2f m\n", direct ? "direct" : "assisted",
           win.river.time, win.river.passes, win.river.passes == 1 ? "" : "s", win.river.margin);
  }
}
