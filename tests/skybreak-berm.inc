// Ride an actual bank in both steering modes. The same button is
// a tuck on the straight and only pumps a bank during the return.
static Ride pumpLine(int route, bool direct, int release, int cancel) {
  Ride r;
  reset(&r, route, true);
  startTrail(&r);
  r.direct = direct;
  int uphill = bankSide(route);
  for (int t = 1; t <= 175; t++) {
    int steer = t <= 72 || t > 148 ? 0 : t <= 128 ? uphill : -uphill;
    r.crouch = t > 72 && t <= release;
    advance(&r, steer, true, cancel == 1 && t == 140, cancel == 2 && t == 140);
    if (t == 128 && release >= 128) {
      assert(r.bankHeight >= .227f && r.berm.load == BERM_PRESS);
      assert(!r.berm.ready && !r.berm.pumps);
    }
    if (t == 145 && release >= 145 && !cancel) {
      assert(r.berm.ready && r.berm.load == BERM_PRESS && r.berm.peak > r.bankHeight);
      Ride copy = r;
      advance(&copy, -uphill, true, false, false);
      assert(copy.berm.pumps == 0);
    }
    if (t == 146 && release == 145 && !cancel) {
      assert(r.berm.pumps == 1 && r.berm.notice == BERM_REPORT && !r.berm.ready);
      assert(r.berm.gain > .4f && r.berm.gain <= 1.53f);
    }
  }
  return r;
}
static void checkBerm(void) {
  for (int k = 0; k < ROUTES; k++) {
    for (int direct = 0; direct <= 1; direct++) {
      Ride pass = pumpLine(k, direct, 145, 0);
      assert(pass.phase == RACING && pass.berm.pumps == 1 && pass.berm.notice > 0);
      assert(!pass.berm.load && !pass.berm.ready && pass.berm.cooldown > 0);
      assert(!pumpLine(k, direct, 118, 0).berm.pumps);
      assert(!pumpLine(k, direct, 171, 0).berm.pumps);
      assert(!pumpLine(k, direct, 145, 1).berm.pumps);
      assert(!pumpLine(k, direct, 145, 2).berm.pumps);
      reset(&pass, k, true);
      assert(!pass.berm.pumps && !pass.berm.gain && !pass.berm.notice);
    }
  }
  Ride early = pumpLine(CROWNLINE, 0, 134, 0), middle = pumpLine(CROWNLINE, 0, 145, 0);
  assert(early.berm.pumps == 1 && early.berm.gain + .17f < middle.berm.gain);
  Ride tuck;
  reset(&tuck, CROWNLINE, true);
  startTrail(&tuck);
  for (int i = 1; i < 540; i++) {
    tuck.crouch = (i / 17) & 1;
    advance(&tuck, 0, true, false, false);
    assert(!tuck.berm.load && !tuck.berm.ready && !tuck.berm.pumps);
  }
  // A partial effort which has already run out on the flat
  // cannot be carried up another bank by holding Down.
  tuck.x = 1.68f;
  tuck.slide = .1f;
  tuck.berm.load = BERM_PRESS - 1;
  tuck.berm.peak = .79f;
  tuck.berm.exit = 2;
  tuck.crouch = true;
  advance(&tuck, 1, true, false, false);
  assert(tuck.berm.load == 1 && tuck.berm.exit == 0);
  assert(tuck.berm.peak < .31f && !tuck.berm.ready);
  printf("Berm timing on %d routes, both steering modes. Crownline gain %.2f m/s\n", ROUTES,
         middle.berm.gain);
}
