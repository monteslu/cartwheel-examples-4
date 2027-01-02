// One pad correction every 0.6 seconds. Aim inside the next turn
// and catch the fork on each landing. These same inputs drive romdev.
static Ride downhill(bool direct, bool steer, bool load, bool print) {
  Ride r;
  startRidge(&r);
  r.direct = direct;
  assert(r.river.active && r.river.open && duelID(&r) == OPEN_RIDGE);
  assert(r.s == RIDGE_START && raceLine(&r) == RIDGE_FINISH);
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
    assert(r.rival <= RIDGE_FINISH && r.s <= RIDGE_FINISH);
    assert(r.x <= ridgeLimit(r.s, 1) + .01f && r.x >= -dropRim(&r, r.s));
    assert(r.duel.line < ridgeLimit(r.rival, 1) && r.duel.line > -ridgeLimit(r.rival, -1));
    if (fabsf(r.river.margin) < 1.6f)
      assert(fabsf(r.x - r.duel.line) > .77f);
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
    Ride straight = downhill(direct, false, false, false);
    Ride cut = downhill(direct, true, false, false);
    Ride fast = downhill(direct, true, true, false);
    assert(fast.river.time < cut.river.time && fast.river.margin < 2.25f);
    assert(!storeRiver(&book, &straight));
    fast.practice = 1;
    assert(!storeRiver(&book, &fast));
    fast.practice = 0;
    assert(storeRiver(&book, &cut) && storeRiver(&book, &fast) && !storeRiver(&book, &cut));
    assert(duelRecord(&book, direct, OPEN_RIDGE) == fast.river.time);
    for (int i = 0; i < DUELS; ++i)
      assert(!duelRecord(&book, direct, i));
    if (!direct)
      assert(!duelRecord(&book, 1, OPEN_RIDGE));
  }
}
