// One pad correction every 0.6 seconds. Aim inside the next turn
// and catch the fork on each landing. These same inputs drive romdev.
static Ride downhill(bool upper, bool direct, bool steer, bool load, bool print) {
  Ride r;
  if (upper)
    startBowl(&r);
  else
    startRidge(&r);
  r.direct = direct;
  float finish = raceLine(&r);
  assert(r.river.active && r.river.open && duelID(&r) == (upper ? SUN_BOWL : OPEN_RIDGE));
  assert(r.s == (upper ? 0 : RIDGE_START) && finish == (upper ? SUN_BOWL_FINISH : RIDGE_FINISH));
  int lifts = 0, redPumps = 0;
  int axis = 0, before = 0;
  float left = 0, right = 0, peak = 0, height = 0;
  while (r.phase == RACING) {
    int t = r.tick;
    assert(t < 1900);
    if (steer && t % 36 == 0) {
      float aim = ridgeApex(r.s + .39f * r.speed);
      float delta = aim - r.x - .24f * r.slide;
      axis = delta > .66f ? 1 : delta < -.66f ? -1 : 0;
    }
    bool press = !load || !(r.bike.airTicks > 2 && r.bike.span > 18 && r.bike.airTicks < r.bike.span - 7);
    if (print && (!t || axis != before || press != !!r.crouch))
      printf("%d %d %d %d\n", direct, t, axis, press);
    if (press && !r.crouch)
      pump(&r);
    r.crouch = press;
    before = axis;
    advance(&r, axis, true, false, false);
    left = fminf(left, r.x);
    right = fmaxf(right, r.x);
    peak = fmaxf(peak, r.bike.speed);
    height = fmaxf(height, r.height);
    if (r.river.redPump == 18) {
      assert(upper && r.guide.airTicks == 0 && r.rival > 58 && r.rival < 66);
      ++redPumps;
    }
    if (r.bike.airTicks == 1)
      ++lifts;
    assert(r.rival <= finish && r.s <= finish);
    assert(r.x <= ridgeLimit(r.s, 1) + .01f && r.x >= -dropRim(&r, r.s));
    assert(r.duel.line < ridgeLimit(r.rival, 1) && r.duel.line > -ridgeLimit(r.rival, -1));
    if (fabsf(r.river.margin) < 1.6f)
      assert(fabsf(r.x - r.duel.line) > .77f);
  }
  if (upper) {
    assert(peak > 33 && height > 9 && r.river.time > 21000 && r.river.time < 23000);
    if (steer && load) {
      assert(left < -3 && right > 3 && r.river.passes && r.s == finish);
      assert(r.phase == FIRST && r.river.margin > 0 && r.river.margin < 3 && r.pumps == 3);
      assert(redPumps == 1 && lifts == 3); // No one-frame releases while climbing across the camber.
    } else
      assert(r.phase == SECOND && r.river.margin < -2 && r.rival == finish);
    return r;
  }
  assert(peak > 37 && height > 4 && r.river.time > 24000 && r.river.time < 28200);
  if (steer) {
    assert(left < -4 && right > 4 && r.river.passes > 0 && r.s == RIDGE_FINISH);
    assert(r.phase == FIRST && r.river.margin > 0 && r.pumps == (load ? 5 : 0));
  } else
    assert(r.phase == SECOND && r.river.margin < -6 && r.rival == RIDGE_FINISH);
  return r;
}
static void ridgeTransfer(bool direct) {
  Ride r;
  startRidge(&r);
  r.direct = direct;
  int enter = direct ? 225 : 135, lean = direct ? 335 : 249;
  int pop = direct ? 353 : 263, turn = direct ? 412 : 318, exit = direct ? 462 : 389;
  pump(&r);
  r.crouch = true;
  for (int t = 0; t < exit; ++t) {
    float axis = t < enter ? 0 : t < lean ? 1 : t < turn ? -1 : 1;
    if (t == pop)
      assert(r.bankHeight > 1.8f && r.x > 6 && canTransfer(&r));
    if (t == turn)
      assert(r.transfer.flight);
    advance(&r, axis, true, false, t == pop);
    assert(r.phase == RACING);
  }
  assert(!r.transfer.flight && r.transfer.runs == 1);
  assert(r.transfer.last > 6 && r.transfer.gain > 0);
}
static void checkOpenRidge(void) {
  RecordBook book = {0};
  for (int direct = 0; direct <= 1; ++direct) {
    ridgeTransfer(direct);
    Ride r;
    startRidge(&r);
    r.direct = direct;
    for (int i = 0; i < 152; ++i)
      advance(&r, 1, true, false, false);
    assert(r.phase == RACING && r.x > 4 && r.bankHeight > 1);
    startRidge(&r);
    r.direct = direct;
    for (int i = 0; i < 210 && r.phase == RACING; ++i)
      advance(&r, -1, true, false, false);
    assert(r.phase == FALL && r.x < -dropRim(&r, r.s));
    Ride straight = downhill(false, direct, false, false, false);
    Ride cut = downhill(false, direct, true, false, false);
    Ride fast = downhill(false, direct, true, true, false);
    assert(fast.river.time < cut.river.time && fast.river.margin < 2.25f);
    assert(!storeRiver(&book, &straight));
    fast.practice = 1;
    assert(!storeRiver(&book, &fast));
    fast.practice = 0;
    assert(storeRiver(&book, &cut) && storeRiver(&book, &fast) && !storeRiver(&book, &cut));
    assert(duelRecord(&book, direct, OPEN_RIDGE) == fast.river.time);
    for (int i = 0; i < DUELS; ++i)
      assert(!duelRecord(&book, direct, i));
    Ride centre = downhill(true, direct, false, false, false);
    Ride noPump = downhill(true, direct, true, false, false);
    Ride high = downhill(true, direct, true, true, false);
    assert(!storeRiver(&book, &centre) && !storeRiver(&book, &noPump));
    assert(storeRiver(&book, &high) && !storeRiver(&book, &high));
    assert(duelRecord(&book, direct, SUN_BOWL) == high.river.time);
    assert(duelRecord(&book, direct, OPEN_RIDGE) == fast.river.time);
    if (!direct) {
      assert(!duelRecord(&book, 1, OPEN_RIDGE));
      assert(!duelRecord(&book, 1, SUN_BOWL));
    }
  }
}
