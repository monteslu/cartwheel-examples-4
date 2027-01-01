// All launches start at the actual approach of a selectable jump. The
// input table works in ticks relative to the jump. No position edits.
typedef struct {
  int hop, lean, release, catch;
} GapLine;
static const GapLine gapLine[2][NOTCHES] = {{{232, 47, 48, 30},
                                             {307, 47, 12, 10},
                                             {242, 47, 48, 10},
                                             {297, 47, 16, 10},
                                             {262, 47, 44, 10},
                                             {197, 47, 52, 50},
                                             {317, 50, 20, 20}},
                                            {{232, 47, 12, 10},
                                             {307, 47, 4, 10},
                                             {242, 41, 4, 10},
                                             {297, 29, 4, 10},
                                             {262, 32, 8, 10},
                                             {197, 29, 0, 10},
                                             {317, 47, 0, 10}}};
static Ride gapAttempt(int n, bool direct, int miss) {
  Ride r;
  const GapLine p = gapLine[direct][n];
  startJump(&r, notches[n].spot, direct);
  float most = 0;
  int ticksBeyond = 0;
  while (r.phase == RACING && r.jump.rolled < ROLLOUT && r.tick < 565) {
    int t = r.tick + 1 - p.hop;
    float predicted = r.x + .26f * r.slide;
    float steer = 0;
    if (direct)
      steer = predicted > .22f ? -1 : predicted < -.22f ? 1 : 0;
    if (t >= -p.lean && t < p.release)
      steer = -1;
    if (t >= p.release && t < p.release + p.catch)
      steer = 1;
    if (miss == 1 && t >= -p.lean)
      steer = -1;
    if (miss == 2)
      steer = 0;
    if (r.jump.launch && !r.jump.landing && r.bike.airTicks == 13)
      assert(startTrailFlip(&r, steer));
    r.pulling = r.flip && (r.tick - r.flipStart) * 100 < (miss == 3 ? 15 : 55) * r.flip;
    if (r.bike.airTicks && r.bike.span - r.bike.airTicks <= 16 && !r.pumpReady)
      pump(&r);
    advance(&r, steer, true, false, t == 0);
    float room = trailEdge(r.route, r.s) + r.x;
    if (room < 0 && r.phase == RACING) {
      ++ticksBeyond;
      assert(r.bike.airTicks > 0 && r.height > 0 && !r.rim.metres);
      most = fmaxf(-room, most);
    }
    if (r.jump.landing && r.jump.rolled < ROLLOUT) {
      RecordBook b = {0};
      assert(!storeNotch(&b, &r));
    }
  }
  if (!miss) {
    assert(r.phase == RACING && ticksBeyond >= 12 && most > .26f);
    assert(r.gap.runs == 1 && r.gap.site == n + 1 && r.gap.last >= CLIFF_MIN);
    assert(r.jump.rank == 4 && r.jump.pump == 1 && r.jump.rolled == ROLLOUT);
  } else
    assert(!r.gap.runs);
  return r;
}
static void checkNotches(void) {
  RecordBook b = {0};
  for (int i = 0; i < NOTCHES; ++i) {
    assert(notchFor(notches[i].spot) == i);
    for (int d = 0; d < 2; d++) {
      Ride r = gapAttempt(i, d, 0);
      assert(!notchRecord(&b, d, i));
      assert(storeJump(&b, &r));
      assert(storeNotch(&b, &r));
      assert(!storeNotch(&b, &r));
      assert(notchRecord(&b, d, i) == (int)roundf(r.gap.last * 10));
      if (d == 0)
        assert(!notchRecord(&b, true, i));
    }
    Ride off = gapAttempt(i, false, 1), line = gapAttempt(i, false, 2), early = gapAttempt(i, false, 3);
    assert(off.phase == FALL && !storeNotch(&b, &off));
    assert(line.phase == RACING && !storeNotch(&b, &line));
    assert(early.jump.rank == 0 && !storeNotch(&b, &early));
  }
  // Medal flags share words with individual records. Test both write
  // orders and ensure practice retries keep their original result.
  for (int i = 0; i < NOTCHES; ++i)
    for (int d = 0; d < 2; d++) {
      int length = notchRecord(&b, d, i);
      for (int j = 0; j < TAKEOFFS; ++j) {
        for (int k = 0; k < 2; k++) {
          Ride diamond;
          startJump(&diamond, j, k);
          diamond.jump.peak = 2600;
          diamond.jump.pump = diamond.jump.trick = 1;
          diamond.jump.rank = 4;
          diamond.jump.rolled = ROLLOUT;
          storeJump(&b, &diamond);
          assert(jumpRecord(&b, k, j) >> 14 == 4);
        }
      }
      assert(length > 0 && notchRecord(&b, d, i) == length);
      Ride r = gapAttempt(i, d, 0);
      r.jump.id = 0;
      r.gap.notice = CLIFF_REPORT;
      r.gap.last += 1;
      assert(!storeNotch(&b, &r));
      r.practice = 0;
      assert(storeNotch(&b, &r));
      assert(notchRecord(&b, d, i) == length + 10);
      int j = NOTCH_FIRST - BIG_AIR_FIRST + i * 2 + d;
      assert(jumpRecord(&b, 0, j) >> 14 == 4 && jumpRecord(&b, 1, j) >> 14 == 4);
    }
  assert(gapCount(&b, false) == NOTCHES && gapCount(&b, true) == NOTCHES);
  assert(sizeof(RecordBook) <= 6144);
  // One continuous Assisted descent. The cuts come in a different
  // order to the jump menu and are approached at race speed.
  static const struct {
    int hop, first, release, inward, spin, letgo, bump;
  } line[NOTCHES] = {
      {1602, 1556, 1657, 1702, 1615, 1661, 1685},        {4080, 4031, 4117, 4162, 4093, 4145, 4173},
      {6340, 6288, 6401, 6401, 6353, 6414, 6450},        {7361, 7318, 7416, 7446, 7374, 7425, 7453},
      {11552, 11512, 11613, 11658, 11565, 11618, 11647}, {12484, 12438, 12545, 12545, 12497, 12558, 12594},
      {13082, 13039, 13137, 13167, 13095, 13143, 13168},
  };
  Ride r;
  reset(&r, CROWNLINE, true);
  startTrail(&r);
  for (int t = 1; t <= 13500 && r.phase == RACING; t++) {
    int i = 0;
    while (i + 1 < NOTCHES && t >= line[i + 1].first)
      i++;
    int steer = t < line[i].first ? 0 : t < line[i].release ? -1 : t < line[i].inward ? 1 : 0;
    if (t == line[i].spin)
      assert(startTrailFlip(&r, steer));
    if (t == line[i].bump)
      pump(&r);
    r.pulling = t >= line[i].spin && t < line[i].letgo;
    r.holdJump = t >= line[i].hop && t < line[i].hop + 3;
    r.crouch = t >= line[i].bump && t < line[i].bump + 3;
    advance(&r, steer, true, false, t == line[i].hop);
    assert(r.tick == t && r.phase != FALL);
    if (!r.bike.airTicks)
      assert(trailEdge(r.route, r.s) + r.x > .25f);
  }
  assert(r.phase == FIRST && r.gap.runs == NOTCHES && r.flips == NOTCHES && r.pumps == NOTCHES);
}
