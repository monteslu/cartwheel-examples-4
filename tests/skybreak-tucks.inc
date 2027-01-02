// A hop and a second, independent tap inside the pull initiate a
// double. A third tuck needs more clearance and another input edge.
static Ride windUp(int spot, bool direct, int hop, int release, int which, int lean) {
  Ride r;
  startJump(&r, spot, direct);
  int extras = 0;
  for (int t = 1; t <= 960 && r.phase == RACING && r.jump.rolled < ROLLOUT; ++t) {
    if (t == hop + 13)
      assert(startTrailFlip(&r, lean));
    int age = r.tick - r.flipStart;
    int end = release == 0   ? openFlip(&r)
              : release == 1 ? closeFlip(&r)
              : release < 0  ? openFlip(&r) - 1
                             : closeFlip(&r) + 1;
    r.pulling = r.flip && age < end;
    if (r.flip && r.bike.span - r.bike.airTicks <= 16 && !r.pumpReady)
      pump(&r);
    float x = r.x + .26f * r.slide;
    int steer = direct ? (x > .22f ? -1 : x < -.22f ? 1 : 0) : 0;
    bool tap = r.flip && ((which >= 2 && age == 12) || (which >= 3 && age == 27));
    bool accepted = tap && r.pulling && tuckAvailable(&r);
    float before = riderTurn(&r);
    advance(&r, steer, true, false, t == hop || tap);
    if (accepted)
      extras++;
    if (r.flip) {
      assert(r.turns == 1 + extras);
      float after = riderTurn(&r);
      assert(after >= before && after - before < .048f);
      assert(after <= r.turns);
      if (accepted) {
        Ride now = r;
        now.tick--;
        assert(fabsf(riderTurn(&now) - before) < .000002f);
      }
      Ride full = r;
      full.tick = r.flipStart + r.flip;
      assert(riderTurn(&full) == r.turns);
    }
  }
  return r;
}
static void checkTucks(void) {
  static const int hop[TAKEOFFS] = {312, 262, 252, 237, 262, 252, 272, 267, 277, 297, 222, 207, 317, 297,
                                    247, 232, 242, 312, 232, 317, 307, 212, 242, 297, 292, 262, 197, 317};
  RecordBook book = {0};
  assert(sizeof(book) == 6144 && length(CLOUDSPIRE) / 45 < TUCK_WORD);
  int turns[2][TAKEOFFS];
  for (int d = 0; d < 2; d++) {
    assert(!multiCount(&book, d));
    int count = 0, triples = 0;
    for (int i = 0; i < TAKEOFFS; i++) {
      Ride single = windUp(i, d, hop[i], 0, 1, -1);
      assert(single.jump.rank == 4 && single.jump.trick == 2);
      assert(storeJump(&book, &single));
      assert(!extraRecord(&book, d, i));
      for (int request = 2; request <= 3; request++) {
        Ride r = windUp(i, d, hop[i], 0, request, 1);
        assert(r.turns == r.flips && r.flips > 0 && r.flips <= request);
        assert(r.jump.trick == r.turns * 2 && r.jump.rank == 4 && r.jump.rolled == ROLLOUT);
        assert(r.jump.landing == single.jump.landing && r.jump.peak == single.jump.peak);
        int extra = r.turns - 1, old = extraRecord(&book, d, i);
        assert(storeJump(&book, &r) == (extra > old));
        assert(!storeJump(&book, &r));
        assert(!storeJump(&book, &single));
        assert(extraRecord(&book, d, i) == extra);
        if (r.turns > 1) {
          Ride last = windUp(i, d, hop[i], 1, request, 0);
          assert(last.turns == r.turns && last.spot == 1 && last.jump.trick == 2 * last.turns - 1);
          Ride early = windUp(i, d, hop[i], -1, request, 0), late = windUp(i, d, hop[i], 2, request, 0);
          assert(early.spot == -1 && late.spot == -2 && !early.flips && !late.flips);
          assert(early.jump.trick < 1 && late.jump.trick < 1);
          assert(!storeJump(&book, &early) && !storeJump(&book, &late));
        }
        turns[d][i] = extra;
      }
      count += turns[d][i] > 0;
      triples += turns[d][i] == 2;
      assert(multiCount(&book, d) == count);
    }
    assert(count == 24 && triples == 7);
  }
  Ride race;
  reset(&race, CLOUDSPIRE, true);
  Recording line = {0};
  line.count = length(CLOUDSPIRE) / STEP_M;
  for (int i = 0; i < line.count; i++)
    line.sample[i] = 1;
  race.phase = FIRST;
  race.tick = line.last = line.count;
  line.flips[TUCK_WORD - 1] = 941;
  assert(storeRace(&book, &line, &race));
  GhostLap lap;
  assert(readLap(&lap, &book, CLOUDSPIRE) && lap.flips[TUCK_WORD - 1] == 941);
  for (int i = 0; i < TAKEOFFS; i++) {
    assert(!lap.flips[TUCK_WORD + i / 4]);
    for (int d = 0; d < 2; d++)
      assert(extraRecord(&book, d, i) == turns[d][i]);
  }
  puts("Big Air, doubles on 24 jumps and triples on 7 with both steering modes. Ghost and multi-flip records "
       "intact.");
}
