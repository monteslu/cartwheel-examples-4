// Only use inputs the player can make. Read the bend ahead, commit
// for a fraction of a second, and load the bike on the long drops.
static Ride runEnduro(bool direct, bool print, bool attack, bool quick, bool *closeWin) {
  Ride r, checkpoint = {0};
  startEnduro(&r);
  r.direct = direct;
  assert(wholeRidge(&r) && duelID(&r) == ENDURO && r.s == 0 && r.river.sector == 0);
  const int cadence = quick ? 9 : direct ? 15 : 14;
  const int pumpAt = quick ? (direct ? 98 : 106) : (direct ? 94 : 98);
  int axis = 0, before = 0, close = 0, follow = 0, half[ENDURO_CHECKS] = {0};
  bool pulled = false;
  while (r.phase == RACING) {
    int t = r.tick;
    assert(t < 12000);
    if (!(t % cadence)) {
      float m = ridgeMeadow(r.s);
      float target = ridgeApex(r.s + .39f * r.speed) * (m + (1 - m) * .09f);
      float delta = target - r.x - .24f * r.slide;
      axis = delta > .66f ? 1 : delta < -.66f ? -1 : 0;
    }
    int air = r.bike.airTicks, left = r.bike.span - air;
    bool brake = attack && (canBrakeTap(&r) || r.tap.stage == TIP_SQUEEZE) &&
                 r.bike.span >= pumpAt + 19 && air >= 45 && r.tap.rotation < .16f;
    int steer = brake ? 0 : axis;
    bool down = !(attack && air > 2 && r.bike.span >= pumpAt && left > 7);
    if (print && (!t || steer != before || brake != pulled || down != !!r.crouch))
      printf("%d %d %d %d %d\n", direct, t, steer, down, brake);
    if (down && !r.crouch)
      pump(&r);
    r.crouch = down;
    before = steer;
    pulled = brake;
    float s = r.s, red = r.rival;
    advance(&r, steer, true, brake, false);
    assert(r.phase != FALL);
    saveCheckpoint(&checkpoint, &r);
    if (checkpoint.tick) {
      assert(wholeRidge(&checkpoint) && checkpoint.practice);
      assert(checkpoint.tick <= r.tick && checkpoint.river.sector <= r.river.sector);
      for (int i = 0; i < checkpoint.river.sector; ++i)
        assert(checkpoint.river.split[i] == r.river.split[i]);
    }
    assert(raceRim(r.rival, -1) + r.duel.line > .5f);
    assert(hypotf(r.river.margin, r.x - r.duel.line) >= .76f);
    close += fabsf(r.river.margin) < 12;
    follow += r.river.margin < 0 && r.river.margin > -18;
    for (int i = 0; i < ENDURO_CHECKS; ++i) {
      if (s < enduroLine[i] && r.s >= enduroLine[i]) {
        assert(!half[i] && r.river.sector == i + 1);
        half[i] = r.tick;
      }
      if (red < enduroLine[i] && r.rival >= enduroLine[i])
        assert(r.river.redSplit[i] == r.tick);
      assert(half[i] == r.river.split[i]);
    }
  }
  assert(r.river.sector == ENDURO_CHECKS && r.river.time > 150000 && r.river.time < 180000);
  for (int i = 0; i < ENDURO_CHECKS; ++i)
    assert(r.river.split[i] && r.river.redSplit[i] && r.river.split[i] < r.tick);
  assert(checkpoint.river.sector == ENDURO_CHECKS);
  for (int i = 0; i < 24; ++i) {
    advance(&checkpoint, 0, true, false, false);
    assert(checkpoint.phase == RACING && checkpoint.practice);
  }
  if (attack) {
    assert((r.phase == FIRST && r.s == raceLine(&r) && r.river.margin > 0) ||
           (r.phase == SECOND && r.rival == raceLine(&r) && r.river.margin < 0));
    assert(r.pumps >= 7 && r.tap.landed >= 3);
    *closeWin = r.phase == FIRST && r.river.passes >= 5 && close * 3 > r.tick * 2 && follow * 3 > r.tick;
  } else
    assert(r.phase == SECOND && r.rival == raceLine(&r));
  return r;
}
static void checkEnduro(bool print) {
  RecordBook book = {0};
  book.flips[CATHEDRAL][36] = 0x192f;
  book.flips[CATHEDRAL][ENDURO_FIRST + 2 * ENDURO_WORDS] = 6;
  for (int d = 0; d < 2; ++d) {
    RecordBook original = book;
    Ride loss = runEnduro(d, false, false, false, NULL);
    assert(!storeRiver(&book, &loss));
    // Rounding near an edge changes the draft on the next straight.
    // Check both steering cadences on native libm builds. At least one
    // must win a close race, including all the passes and split checks.
    // The cartridge recording must always win on its original inputs.
    bool close = false;
    Ride win = runEnduro(d, print, true, false, &close);
    if (!print) {
      bool fast = false;
      Ride other = runEnduro(d, false, true, true, &fast);
      if (fast && !close)
        win = other;
      close |= fast;
    }
    assert(close && win.phase == FIRST);
    win.practice = 1;
    assert(!storeRiver(&book, &win));
    win.practice = 0;
    --win.river.sector;
    assert(!storeRiver(&book, &win));
    ++win.river.sector;
    assert(!memcmp(&book, &original, sizeof book));
    assert(storeRiver(&book, &win));
    assert(!storeRiver(&book, &win));
    assert(duelRecord(&book, d, ENDURO) == win.river.time);
    ++win.river.time;
    assert(!storeRiver(&book, &win));
    for (int i = 0; i < ENDURO_CHECKS; ++i)
      assert(enduroSplit(&book, d, i) == win.river.split[i]);
    RecordBook mask = book;
    memset(&mask.flips[CATHEDRAL][enduroSlot(d)], 0, ENDURO_WORDS * sizeof(uint16_t));
    assert(!memcmp(&mask, &original, sizeof book));
  }
}
