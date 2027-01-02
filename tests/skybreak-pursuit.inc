// Lose or win Sun Bowl. Recover a gap, protect a lead or let Red back
// through. Look 440 ms ahead. Guard a lead a tick sooner when
// Direct steering leaves all the corrections to the player.
static Ride lastLeg(int lead, bool direct, bool attack, bool print) {
  Ride r;
  startPursuit(&r, lead);
  r.direct = direct;
  assert(r.s == RIDGE_START && r.river.pursuit && r.river.open == LOWER_RIDGE);
  assert(fabsf(r.river.margin * 100 - lead) < .09f);
  int axis = 0, before = 0;
  int cycle = lead > 0 && direct ? 38 : 39;
  // Different math libraries can put a photo finish on either side
  // of the centimetre rounding point. Test the same buttons with
  // both neighbouring starts. Leave each bike on its measured line.
  Ride neighbour[2];
  for (int i = 0; i < 2; ++i) {
    startPursuit(&neighbour[i], lead + (i ? 1 : -1));
    neighbour[i].direct = direct;
  }
  while (r.phase == RACING) {
    int t = r.tick;
    assert(t < 1870);
    if (t % cycle == 0) {
      float aim = ridgeApex(r.s + .44f * r.speed);
      float delta = aim - r.x - .24f * r.slide;
      axis = delta > .66f ? 1 : delta < -.66f ? -1 : 0;
    }
    bool press = !attack || !(r.bike.airTicks > 2 && r.bike.span > 18 && r.bike.airTicks < r.bike.span - 7);
    if (print && (!t || axis != before || press != !!r.crouch))
      printf("%d %d %d %d %d\n", direct, lead > 0, t, axis, press);
    if (press && !r.crouch)
      pump(&r);
    r.crouch = press;
    for (int i = 0; i < 2; ++i) {
      Ride *other = &neighbour[i];
      if (!attack || other->phase != RACING)
        continue;
      if (press && !other->crouch)
        pump(other);
      other->crouch = press;
      advance(other, axis, true, false, false);
    }
    before = axis;
    advance(&r, axis, true, false, false);
    if (fabsf(r.river.margin) < 1.6f)
      assert(fabsf(r.x - r.duel.line) > .77f);
  }
  if (attack) {
    assert(r.phase == FIRST && r.river.passes && r.river.margin > 0 && r.pumps == 5);
    assert(r.river.time > 26000 && r.river.time < 27500);
    for (int i = 0; i < 2; ++i) {
      Ride *other = &neighbour[i];
      while (other->phase == RACING && other->tick < r.tick + 40)
        advance(other, axis, true, false, false);
      assert(other->phase == FIRST && other->pumps == 5);
    }
  } else
    assert(r.phase == SECOND && r.river.margin < -1);
  return r;
}
static void checkPursuit(bool print) {
  RecordBook book = {0};
  for (int d = 0; d <= 1; ++d) {
    assert(!pursuitRecord(&book, d));
    Ride solo = downhill(false, d, true, true, false);
    assert(storeRiver(&book, &solo));
    for (int won = 0; won <= 1; won++) {
      Pursuit card;
      openPursuit(&card, &book, OPEN_RIDGE, d);
      assert(!advancePursuit(&card) && !scorePursuit(&card, &book, &solo));
      Ride top = downhill(true, d, won, won, false);
      top.practice = 1;
      assert(!scorePursuit(&card, &book, &top));
      top.practice = 0;
      assert(scorePursuit(&card, &book, &top) && !scorePursuit(&card, &book, &top));
      assert(card.carry == roundf(100 * top.river.margin));
      assert(advancePursuit(&card) && card.leg == 2 && !advancePursuit(&card));
      assert(!scorePursuit(&card, &book, &solo));
      Pursuit lost = card;
      Ride late = lastLeg(card.carry, d, false, false);
      assert(scorePursuit(&lost, &book, &late) && !lost.upgrade);
      Ride home = lastLeg(card.carry, d, true, print);
      home.practice = 1;
      assert(!scorePursuit(&card, &book, &home) && !card.posted);
      home.practice = 0;
      home.direct ^= 1;
      assert(!scorePursuit(&card, &book, &home));
      home.direct ^= 1;
      int best = card.best, margin = (int)roundf(100 * home.river.margin);
      assert(scorePursuit(&card, &book, &home) && !scorePursuit(&card, &book, &home));
      assert(card.posted && card.upgrade == (margin > best) && card.best == (margin > best ? margin : best));
      assert(pursuitRecord(&book, d) == card.best && !storeRiver(&book, &home));
      assert(duelRecord(&book, d, OPEN_RIDGE) == solo.river.time);
      assert(advancePursuit(&card) && card.leg == 1 && !card.carry && !card.upgrade);
    }
  }
  for (int cm = -700; cm <= 700; ++cm) {
    Ride r;
    startPursuit(&r, cm);
    assert(fabsf(100 * r.river.margin - fmaxf(-PURSUIT_CM, fminf(PURSUIT_CM, cm))) < .09f);
    if (abs(cm) < 200)
      assert(fabsf(r.duel.line) > 1.2f);
  }
}
