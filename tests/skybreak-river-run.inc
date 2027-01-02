// Digital controller runs. A one-tick change in the last pass decides
// the race before either wheel can touch down on the far side.
static Ride riverRace(int direct, int move, int span, int side, bool tuck) {
  Ride bike;
  startRiverRun(&bike);
  bike.direct = direct;
  assert(bike.river.active && bike.trail && bike.phase == RACING && bike.route == CROWNLINE);
  float bestDraft = 0;
  while (bike.phase == RACING) {
    assert(!canChallenge(&bike));
    assert(bike.river.time == 0 && bike.tick < 1300);
    int press = bike.tick + 1;
    bike.crouch = tuck;
    advance(&bike, press >= move && press < move + span ? side : 0, true, false, false);
    bestDraft = fmaxf(bestDraft, bike.draft);
  }
  assert(bestDraft > .67f);
  assert(bike.rival <= RIVER_FINISH && bike.s <= RIVER_FINISH);
  if (bike.phase != FALL) {
    assert(fmaxf(bike.rival, bike.s) == RIVER_FINISH);
    assert((bike.river.margin >= 0) == (bike.phase == FIRST));
    assert(bike.river.time > 17000 && bike.river.time < 20000);
    assert(fabsf(bike.river.time * .060f - bike.tick + .5f) < .531f);
  }
  return bike;
}
static void checkRiver(void) {
  RecordBook times = {0};
  for (int d = 0; d < 2; d++) {
    assert(!riverRecord(&times, d));
    Ride coast = riverRace(d, 0, 0, 0, false), follow = riverRace(d, 0, 0, 0, true);
    assert(coast.phase == SECOND && follow.phase == SECOND && follow.river.margin > coast.river.margin);
    int tick = d ? 945 : 973, duration = d ? 26 : 22;
    Ride miss = riverRace(d, tick + 1, duration, 1, true);
    Ride pass = riverRace(d, tick, duration, 1, true);
    assert(miss.phase == SECOND && miss.river.margin < 0 && miss.river.margin > -.15f);
    assert(pass.phase == FIRST && pass.river.margin > .01f && pass.river.margin < .035f &&
           pass.river.passes == 1);
    assert(miss.tick == pass.tick && pass.river.time < miss.river.time);
    assert(pass.height > 1.5f && pass.guide.height > 1.5f);
    Ride fall = riverRace(d, 199, 112, -1, true);
    assert(fall.phase == FALL && !fall.river.time);
    assert(!storeRiver(&times, &coast) && !storeRiver(&times, &miss) && !storeRiver(&times, &fall));
    Ride practice = pass;
    practice.practice = 1;
    assert(!storeRiver(&times, &practice));
    assert(!storeTrail(&times, &pass) && !storeTrailStreak(&times, &pass));
    RecordBook prior = times;
    assert(storeRiver(&times, &pass) && !storeRiver(&times, &pass));
    assert(riverRecord(&times, d) == pass.river.time);
    prior.flips[NARROWS][RIVER_FIRST + d] = pass.river.time;
    assert(memcmp(&prior, &times, sizeof times) == 0);
    Ride early = riverRace(d, 380, 27, 1, true);
    assert(early.phase == FIRST && early.river.margin > 3 && early.river.time < pass.river.time);
    assert(storeRiver(&times, &early) && !storeRiver(&times, &pass));
    assert(riverRecord(&times, d) == early.river.time);
    printf("River Run %s: %d ms, %.1f cm, one tick later %.1f cm, early win %d ms\n",
           d ? "direct" : "assisted", pass.river.time, pass.river.margin * 100, miss.river.margin * 100,
           early.river.time);
  }
}

// Ride through all four drops with the same digital inputs a player
// can use. Centre the bars with brief corrections on Direct steering.
static Ride wireRace(int direct, int landings, bool dive) {
  Ride r;
  startHighWire(&r);
  assert(r.trail && r.phase == RACING && r.route == CROWNLINE && r.river.wire && r.river.active);
  assert(r.s == WIRE_START && r.river.margin > 2.9f && r.river.margin < 3.1f);
  assert(r.marker == 5 && r.bike.speed < r.guide.speed);
  r.direct = direct;
  int jumps = 0;
  bool air = false;
  while (r.phase == RACING) {
    assert(!canChallenge(&r) && r.tick < 1600);
    assert(r.river.time == 0 && raceLine(&r) == WIRE_FINISH);
    int left = r.bike.span - r.bike.airTicks;
    bool flying = r.bike.airTicks && r.bike.span >= TRICK_FLIGHT;
    if (flying && !air)
      ++jumps;
    air = flying;
    bool load = air && (landings & (1 << (jumps - 1)));
    bool tuck = !load || left <= 8;
    if (tuck && !r.crouch)
      pump(&r);
    r.crouch = tuck;
    float aim = r.x + .24f * r.slide;
    float steer = direct && fabsf(aim) > .118f ? copysignf(1, -aim) : 0;
    advance(&r, dive ? -1 : steer, true, false, false);
  }
  if (!dive) {
    assert(r.phase == FIRST || r.phase == SECOND);
    assert(jumps == 4 && r.river.time > 22000 && r.river.time < 24000);
    assert(fmaxf(r.s, r.rival) == WIRE_FINISH && ((r.phase == FIRST) == (r.river.margin >= 0)));
    assert(fabsf(r.river.time * .06f - r.tick + .5f) < .531f);
  }
  return r;
}
static void checkWire(void) {
  RecordBook book = {0};
  for (int d = 0; d < 2; d++) {
    Ride first = riverRace(d, 380, 27, 1, true);
    assert(storeRiver(&book, &first));
    assert(!duelRecord(&book, d, 1));
    Ride idle = wireRace(d, 0, false), late = wireRace(d, 8, false);
    Ride pass = wireRace(d, d ? 2 : 1, false), fast = wireRace(d, 15, false), fall = wireRace(d, 0, true);
    assert(fall.phase == FALL && !fall.river.time);
    assert(idle.phase == SECOND && !idle.pumps && idle.river.margin < -1);
    assert(late.phase == SECOND && late.pumps == 1 && late.river.margin > idle.river.margin);
    assert(pass.phase == FIRST && pass.pumps == 1 && pass.river.margin > 0 && pass.river.margin < .24f);
    assert(fast.phase == FIRST && fast.pumps == 4 && fast.river.passes >= 2);
    assert(fast.river.time < pass.river.time && fast.river.margin > 3.8f);
    Ride practice = fast;
    practice.practice = 1;
    assert(!storeRiver(&book, &practice) && !storeRiver(&book, &fall) && !storeRiver(&book, &idle));
    assert(storeRiver(&book, &pass));
    RecordBook expected = book;
    expected.flips[NARROWS][RIVER_FIRST + 2 + d] = fast.river.time;
    assert(storeRiver(&book, &fast) && !storeRiver(&book, &pass));
    assert(duelRecord(&book, d, 1) == fast.river.time && riverRecord(&book, d) == first.river.time);
    assert(memcmp(&expected, &book, sizeof book) == 0);
    printf("High Wire %s: tuck %+.2f m, one pump %+.2f m, four pumps %+.2f m in %d ms, %d lead changes\n",
           d ? "direct" : "assisted", idle.river.margin, pass.river.margin, fast.river.margin,
           fast.river.time, fast.river.passes);
  }
}
