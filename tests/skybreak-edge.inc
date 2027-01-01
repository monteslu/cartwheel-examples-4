// Only use steering and the tuck, starting from rest on the real
// gradient. Reverse the entire input sequence on right-hand drops.
static Ride carveEdge(int route, int direct, int cancel) {
  static const int turn[2][ROUTES] = {{53, 50, 48, 52, 50, 48, 55}, {65, 51, 51, 62, 62, 56, 58}};
  Ride r;
  reset(&r, route, true);
  startTrail(&r);
  r.direct = direct;
  int ready = 0;
  for (int t = 1; t <= 128 && r.phase == RACING; t++) {
    int side = bankSide(route);
    bool out = t <= turn[direct][route] || cancel == 6;
    int steer = out ? -side : side;
    if (cancel == 1 && !out)
      steer = 0;
    bool stop = cancel && ready && t == ready + 1;
    r.crouch = !(cancel == 2 && t > 69) && !(cancel == 5 && ready);
    advance(&r, steer, true, stop && cancel == 3, stop && cancel == 4);
    if (!ready && r.rim.ready) {
      ready = t;
      assert(r.rim.metres >= EDGE_LENGTH && r.rim.nearest < EDGE_WIDTH);
      assert(!r.rim.gain && !r.rim.runs);
    }
    if (r.rim.runs) {
      assert(ready && r.rim.notice == EDGE_REPORT && r.rim.cooldown > 0);
      assert(!r.rim.metres && !r.rim.ready && r.rim.last >= EDGE_LENGTH);
      assert(r.rim.best == r.rim.last && r.rim.gain > 0 && r.rim.gain <= 2.45f);
      assert(r.fastest >= r.bike.speed && r.phase == RACING);
      break;
    }
  }
  if (cancel == 3 || cancel == 4 || cancel == 5)
    assert(ready);
  return r;
}

static void checkEdge(void) {
  RecordBook book = {0};
  assert(sizeof book == 6144);
  for (int direct = 0; direct <= 1; direct++)
    for (int k = 0; k < ROUTES; k++) {
      Ride r = carveEdge(k, direct, 0);
      assert(r.rim.runs == 1 && !edgeRecord(&book, &r));
      r.practice = 1;
      assert(!storeEdge(&book, &r));
      r.practice = 0;
      assert(storeEdge(&book, &r) && !storeEdge(&book, &r));
      assert(edgeRecord(&book, &r) == (int)roundf(10 * r.rim.best));
      assert(!manualRecord(&book, &r) && !slideRecord(&book, &r));
      // A second turn while the first is on screen is never paid.
      r.s = 0;
      r.x = -bankSide(k) * (downhillEdge(k, 0) - .29f);
      r.slide = 0;
      r.crouch = true;
      advance(&r, 0, true, false, false);
      assert(!r.rim.metres && r.rim.runs == 1);
    }
  for (int d = 0; d < 2; d++)
    for (int i = 0; i < TAKEOFFS; i++) {
      Ride r;
      reset(&r, takeoffs[i].route, true);
      startTrail(&r);
      r.direct = d;
      r.jump = (BigAir){.id = i + 1, .rolled = ROLLOUT, .rank = 4, .peak = 559, .pump = 1, .trick = 1};
      assert(!jumpRecord(&book, d, i) && storeJump(&book, &r));
      assert(jumpRecord(&book, d, i) == (4 << 14) + 559);
    }
  for (int d = 0; d < 2; d++)
    for (int k = 0; k < ROUTES; k++) {
      Ride r = carveEdge(k, d, 0);
      assert(edgeRecord(&book, &r) == (int)roundf(10 * r.rim.best));
      r.rim.last += 14;
      assert(storeEdge(&book, &r));
      for (int u = 0; u < 2; u++)
        assert(jumpRecord(&book, u, 2 * k + d) == (4 << 14) + 559);
    }
  for (int i = 1; i <= 6; i++) {
    Ride r = carveEdge(CROWNLINE, 0, i);
    assert(r.rim.runs == (i == 5));
    if (i == 6)
      assert(r.phase == FALL && !r.rim.ready && !r.rim.metres);
  }
  // A charge cannot survive a hop, an inactive stick, a widening
  // cliff, a skid, a stop, or a session in Big Air.
  for (int i = 0; i < 6; i++) {
    Ride r;
    reset(&r, CROWNLINE, true);
    startTrail(&r);
    r.rim = (EdgeRun){.metres = 7, .nearest = .13f, .ready = 1, .turn = 10};
    r.crouch = 1;
    r.slide = i == 2 ? 0 : 2;
    if (i == 1)
      r.rim.turn = 0;
    if (i == 3)
      r.bike.speed = 3;
    if (i == 4)
      r.jump.id = 1;
    advance(&r, 0, 1, i == 5, i == 0);
    assert(!r.rim.ready && !r.rim.runs && !r.rim.metres);
  }
  puts("Edge runs: seven routes, two steering modes, all Diamond flags and cancel paths");
}
