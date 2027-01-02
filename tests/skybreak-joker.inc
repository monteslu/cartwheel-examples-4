// A controller has to steer between both pairs on the same trail.
// Use the marked dirt as our reference, even when the ridge bends.
static void checkPosts(int upper) {
  Ride r;
  startJoker(&r, upper);
  int me = OPPONENTS;
  Joker *j = &r.four.joker;
  assert(jokerCount(&r) == (upper ? 3 : 4));
  assert(!jokerLine(&r, -1) && !jokerLine(&r, jokerCount(&r)));
  for (int i = 0; i < jokerCount(&r); ++i) {
    const JokerLine *p = jokerLine(&r, i);
    for (int exit = 0; exit < 2; exit++) {
      float s = exit ? p->exit : p->entry, x = exit ? p->last : p->first;
      MeadowTrail trail = meadowTrail(s);
      assert(trail.press > .2f && fabsf(trail.cut - x) < .25f);
      assert(fabsf(trail.line - x) > p->halfWidth + .24f);
      for (int side = -1; side <= 1; side += 2)
        assert(ridgeLimit(s, side) > side * x + p->halfWidth + .5f);
    }
    // Nearest tick alone puts this bike outside the poles. Interpolate
    // at the loop, then deliberately run wide at the exit.
    float x = p->first + p->halfWidth;
    passJoker(&r, me, p->entry - .1f, p->entry + .2f, x - .06f, x + .06f);
    assert(j->entry[me] == i + 1 && !j->clear[me]);
    x = p->last + p->halfWidth + .01f;
    passJoker(&r, me, p->exit - .1f, p->exit, x, x);
    assert(!j->entry[me] && !j->clear[me] && j->missed == i + 1 && j->choice[me] == i + 1);
    assert(missedJoker(&r, me) == (i == jokerCount(&r) - 1));
    // No second try by recrossing the same exit without an entry.
    passJoker(&r, me, p->exit - .1f, p->exit, p->last, p->last);
    assert(!j->clear[me]);
  }
  startFourCross(&r, upper);
  passJoker(&r, me, 0, raceLine(&r), 0, 0);
  assert(!j->active && !j->entry[me] && !j->clear[me] && !missedJoker(&r, me));
}

typedef struct { int cadence, strength, bias; } ForkInput;
static Ride rideFork(int upper, int direct, int target, ForkInput pad, bool print) {
  Ride r;
  startJoker(&r, upper);
  r.direct = direct;
  const JokerLine *p = jokerLine(&r, target);
  Joker *j = &r.four.joker;
  int axis = 0, last = -1, stamp = 0;
  while (r.phase == RACING) {
    int t = r.tick;
    assert(t < 3600);
    if (p && t % pad.cadence == 0) {
      float strength = .24f + pad.strength * .12f, bias = .26f * pad.bias - .39f;
      float aim = strength * ridgeApex(r.s + .39f * r.speed) + bias;
      if (!j->clear[OPPONENTS] && r.s <= p->exit && gapAlong(r.s, p->entry) < 9 + 1.22f * r.bike.speed) {
        float u = fmaxf(0, fminf(1, (r.s + .285f * r.speed - p->entry) / (p->exit - p->entry)));
        aim = p->first + u * (p->last - p->first);
      }
      float d = aim - r.x - .24f * r.slide;
      axis = d > .49f ? 1 : d < -.49f ? -1 : 0;
    }
    int air = r.bike.airTicks;
    bool down = !(air > 2 && r.bike.span >= 79 && r.bike.span - air > 7);
    if (down && !r.crouch)
      pump(&r);
    r.crouch = down;
    bool tap = (canBrakeTap(&r) || r.tap.stage == TIP_SQUEEZE) &&
               r.bike.span >= 103 && air >= 42 && r.tap.rotation < .16f;
    int steer = tap ? 0 : axis, keys = steer + 1 + 4 * tap + 8 * down;
    if (print && keys != last)
      printf("%d %d %d %d %d %d %d\n", upper, direct, target + 1, t, steer, down, tap);
    last = keys;
    advance(&r, steer, true, tap, false);
    if (stamp)
      assert(stamp == j->clear[OPPONENTS] && !j->entry[OPPONENTS]);
    stamp = j->clear[OPPONENTS];
  }
  return r;
}

static void checkJoker(bool print) {
  // The slower library paths also get all seven attempts. Record four
  // tight finishes on the cartridge math library and one missed run.
  static const ForkInput line[2][2][4] = {
      {{{9, 0, 1}, {9, 4, 0}, {7, 2, 1}, {9, 4, 3}}, {{7, 4, 1}, {7, 4, 3}, {9, 2, 2}, {5, 4, 1}}},
      {{{7, 0, 1}, {9, 2, 2}, {9, 0, 3}}, {{7, 4, 2}, {7, 2, 2}, {7, 0, 2}}}};
  static const int chosen[2][2] = {{3, 2}, {1, 0}};
  RecordBook book = {0};
  for (int upper = 0; upper <= 1; ++upper) {
    checkPosts(upper);
    for (int direct = 0; direct <= 1; ++direct) {
      Ride lost = rideFork(upper, direct, -1, (ForkInput){0}, print);
      assert(lost.phase == SECOND && missedJoker(&lost, OPPONENTS));
      assert(!storeRiver(&book, &lost) && !crossBest(&book, &lost));
      int best = 0;
      for (int k = 0; k < (upper ? 3 : 4); ++k) {
        if (print && k != chosen[upper][direct])
          continue;
        Ride r = rideFork(upper, direct, k, line[upper][direct][k], print);
        assert(r.phase == FIRST && r.four.place == 1 && r.four.gains >= 3);
        assert(r.four.joker.clear[OPPONENTS] == k + 1 && !missedJoker(&r, OPPONENTS));
        assert(!missedJoker(&r, r.four.leader));
        bool record = !best || r.river.time < best;
        assert(storeRiver(&book, &r) == record);
        if (record)
          best = r.river.time;
        assert(crossBest(&book, &r) == best);
        r.river.time = 1;
        r.practice = 1;
        assert(!storeRiver(&book, &r));
        r.practice = 0;
        r.four.joker.clear[OPPONENTS] = 0;
        assert(!storeRiver(&book, &r));
        r.four.joker.active = 0;
        assert(!crossBest(&book, &r));
      }
    }
  }
  // The last gate on Cloudspire and the Sweep awards straddle the
  // four times. A new ghost must preserve all four records and read
  // without any phantom tricks in the reserved space.
  unsigned char times[8];
  memcpy(times, &book.tricks[CLOUDSPIRE][JOKER_START], sizeof times);
  book.tricks[CLOUDSPIRE][SWEEP_ROW] = 0xfc;
  Recording run = {.count = length(CLOUDSPIRE) / STEP_M};
  for (int i = 0; i < run.count; i++)
    run.sample[i] = 15;
  run.last = run.count * 15;
  run.tricks[JOKER_START - 1] = 2;
  Ride fin = {.route = CLOUDSPIRE, .phase = FIRST, .tick = run.last};
  assert(storeRace(&book, &run, &fin));
  assert(!memcmp(times, &book.tricks[CLOUDSPIRE][JOKER_START], sizeof times));
  assert(book.tricks[CLOUDSPIRE][SWEEP_ROW] == 0xfc);
  GhostLap lap;
  assert(readLap(&lap, &book, CLOUDSPIRE) && lap.tricks[JOKER_START - 1] == 2);
  for (int i = JOKER_START; i < TRICK_BYTES; ++i)
    assert(!lap.tricks[i]);
  if (!print)
    puts("Joker: all seven forks won in both steering modes, missed pairs and saved ghosts checked");
}
