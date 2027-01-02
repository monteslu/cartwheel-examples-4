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
