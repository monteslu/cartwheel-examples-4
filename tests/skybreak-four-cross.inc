// The first and second columns select a hill and a steering mode.
// Every action after them is a regular 60 Hz controller transition.
static Ride raceFour(int upper, int direct, int cadence, bool print, int delay) {
  Ride r, saved = {0};
  startFourCross(&r, upper);
  r.direct = direct;
  int axis = 0, old = 0, draft = 0;
  bool squeezed = false;
  assert(r.four.active && r.four.place == FIELD && r.river.open == (upper ? UPPER_RIDGE : LOWER_RIDGE));
  while (r.phase == RACING) {
    int t = r.tick;
    assert(t < 4400);
    if (t % cadence == 0) {
      float d = ridgeApex(r.s + .39f * r.speed) - r.x - .24f * r.slide;
      axis = d > .66f ? 1 : d < -.66f ? -1 : 0;
    }
    int air = r.bike.airTicks;
    bool down = !(air > 2 && r.bike.span >= 79 && r.bike.span - air > 7);
    bool tap = (canBrakeTap(&r) || r.tap.stage == TIP_SQUEEZE) &&
               r.bike.span >= 103 && air >= 42 && r.tap.rotation < .16f;
    bool brake = tap || (delay && t > 90 && t < 90 + delay);
    int steer = tap ? 0 : axis;
    if (print && (!t || old != steer || squeezed != brake || down != !!r.crouch))
      printf("%d %d %d %d %d %d\n", upper, direct, t, steer, down, brake);
    if (down && !r.crouch)
      pump(&r);
    old = steer;
    squeezed = brake;
    r.crouch = down;
    FourCross previous = r.four;
    advance(&r, steer, true, brake, false);
    assert(r.phase != FALL);
    saveCheckpoint(&saved, &r);
    if (saved.tick)
      assert(saved.practice && saved.four.active && saved.tick <= r.tick);
    draft += r.draft > .15f;
    for (int i = 0; i < OPPONENTS; i++) {
      const Challenger *a = &r.four.rider[i];
      assert(isfinite(a->s) && isfinite(a->bike.speed) && a->bike.height >= 0);
      assert(a->s < raceLine(&r) + 36 && fabsf(previous.rider[i].line - a->line) < .2f);
      assert(fabsf(a->line) < raceRim(a->s, a->line < 0 ? -1 : 1));
      for (int j = i + 1; j < FIELD; j++) {
        float s = j < OPPONENTS ? r.four.rider[j].s : r.s;
        float x = j < OPPONENTS ? r.four.rider[j].line : r.x;
        if (fabsf(gapAlong(a->s, s)) < 1.75f)
          assert(fabsf(a->line - x) > .88f);
      }
    }
  }
  assert(r.s == raceLine(&r) && r.place == r.four.place);
  int rank = 1;
  for (int i = 0; i < OPPONENTS; ++i)
    rank += r.four.rider[i].s > r.s;
  assert(rank == r.place && (r.phase == FIRST) == (r.place == 1));
  if (!delay) {
    assert(draft > r.tick / 8);
    assert(saved.tick && saved.practice && saved.four.active && saved.place == saved.four.place);
    for (int t = 0; t < 24; ++t) {
      advance(&saved, 0, true, false, false);
      assert(saved.phase == RACING && saved.practice && saved.four.active);
      assert(saved.x + raceRim(saved.s, -1) >= 1.31f);
    }
  }
  return r;
}
static void checkFourCross(bool print) {
  RecordBook book = {0};
  book.flips[ICEFALL][48] = 0x7b64;
  book.flips[ICEFALL][61] = 0x17aa;
  for (int upper = 0; upper < 2; ++upper) {
    for (int direct = 0; direct < 2; ++direct) {
      int cadence = (upper ? 10 : 13) + direct;
      Ride ride = raceFour(upper, direct, cadence, print, 0);
      if (print) {
        assert(ride.phase == FIRST && ride.four.gains >= 3);
        continue;
      }
      // Keep steering in the loop. The same pattern of button presses
      // can put a tyre on opposite sides of a pass on different libms.
      for (int i = 5; ride.phase != FIRST && i <= 16; i++)
        ride = raceFour(upper, direct, i, false, 0);
      assert(ride.phase == FIRST && ride.four.gains >= 3);
      assert(!crossBest(&book, &ride) && storeRiver(&book, &ride));
      assert(crossBest(&book, &ride) == ride.river.time);
      assert(!duelRecord(&book, direct, duelID(&ride)));
      uint16_t *stats = book.flips[ICEFALL] + crossSlot(&ride);
      assert(stats[1] == 1 && stats[2] == 1);
      ride.practice = 1;
      ride.river.time -= 35;
      assert(!storeRiver(&book, &ride) && stats[2] == 1);
      Ride late = raceFour(upper, direct, 14, false, 1200);
      assert(late.place == 4 && late.phase == SECOND && !storeRiver(&book, &late));
      for (int i = 0; i < OPPONENTS; ++i)
        assert(late.four.rider[i].time > 0 && late.four.rider[i].bike.speed == 0);
    }
  }
  if (!print) {
    assert(book.flips[ICEFALL][48] == 0x7b64 && book.flips[ICEFALL][61] == 0x17aa);
    puts("Four Cross: all four grids, passing clearance, runout, record separation");
  }
}
