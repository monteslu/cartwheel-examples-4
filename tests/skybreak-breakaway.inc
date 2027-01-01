// Branch from the same instant into a tuck, a pass and a long brake.
// Use digital taps at six decisions per second, including on Direct.
static int passInput(const Ride *r, bool pass) {
  float aim = pass && r->duel.gap < 4.64f && r->duel.gap > -1.93f ? .79f * bankSide(r->route) : 0;
  float error = r->x + .212f * r->slide - aim;
  return error > .25f ? -1 : error < -.25f ? 1 : 0;
}
static Ride sprintPast(Ride r, bool pass, bool brake) {
  int steer = 0, blocked = 0;
  float wake = 0;
  assert(challenge(&r));
  assert(!challenge(&r) && r.duel.attempts == 1);
  while (r.duel.time && r.phase == RACING) {
    if (r.duel.elapsed % 10 == 0)
      steer = passInput(&r, pass);
    r.crouch = !brake;
    advance(&r, steer, !brake, brake, false);
    assert(r.duel.elapsed > 0 && r.duel.elapsed <= CHASE_LIMIT);
    if (r.duel.time)
      assert(r.duel.elapsed + r.duel.time == CHASE_LIMIT);
    if (fabsf(r.duel.gap) < 1.75f)
      assert(fabsf(r.x - riderLine(&r, r.rival, r.s)) >= .7f);
    blocked += r.duel.blocked > 0;
    wake = fmaxf(wake, r.draft);
  }
  assert(r.phase == RACING && !r.duel.time && !r.draft && !canChallenge(&r));
  assert(r.duel.notice == CHASE_NOTICE && r.duel.won == pass && r.duel.wins == pass);
  if (brake)
    assert(wake == 0 && r.duel.gap > 39 && r.duel.elapsed < CHASE_LIMIT);
  else if (pass)
    assert(wake > .6f && r.duel.ahead == HOLD_LEAD && r.duel.gap < -.65f);
  else
    assert(blocked && r.duel.elapsed == CHASE_LIMIT && !r.duel.ahead);
  return r;
}
// The guide catches up just as the player comes off the lip in the
// Narrows. A speed estimate from the tyres used to shove the rider
// across half a metre in two frames as the bikes crossed.
static void checkAirbornePass(void) {
  Ride r;
  reset(&r, NARROWS, true);
  startTrail(&r);
  r.direct = 1;
  int steer = 0;
  while (r.tick < 10700) {
    if (r.tick % 10 == 0) {
      float e = r.x + .212f * r.slide;
      steer = e > .28f ? -1 : e < -.28f ? 1 : 0;
    }
    advance(&r, steer, true, false, false);
    assert(r.phase == RACING);
  }
  assert(challenge(&r));
  int alongside = 0;
  for (int i = 0; i < 900; i++) {
    bool live = r.duel.time > 0;
    r.crouch = live;
    if (i % 10 == 0)
      steer = passInput(&r, live);
    float x = r.x, lane = r.duel.line;
    advance(&r, steer, true, false, live && (i + 1) % 183 == 99);
    assert(r.phase == RACING);
    assert(fabsf(x - r.x) < .081f && fabsf(lane - r.duel.line) < .059f);
    float run = courseRun(NARROWS, r.s) - courseRun(NARROWS, r.rival);
    float rise = elevation(NARROWS, r.s) - elevation(NARROWS, r.rival);
    if (r.duel.won && hypotf(run, rise) < 1.75f) {
      ++alongside;
      assert(fabsf(r.x - r.duel.line) > .62f);
    }
  }
  assert(r.duel.wins == 1 && alongside > 5 && r.s < r.rival);
}
static void checkBreakaway(void) {
  checkAirbornePass();
  RecordBook earned = {0};
  earned.trail[CROWNLINE] = 10201;
  earned.direct[TIDEFALL] = 9949;
  RecordBook prefix = earned;
  for (int k = 0; k < ROUTES; k++)
    for (int direct = 0; direct < 2; direct++) {
      Ride start;
      reset(&start, k, true);
      assert(!challenge(&start));
      startTrail(&start);
      start.direct = direct;
      assert(canChallenge(&start));
      Ride slow = start;
      slow.bike.speed = 3.9f;
      assert(!challenge(&slow) && slow.duel.refused);
      while (start.tick < 110)
        advance(&start, 0, true, false, false);
      assert(canChallenge(&start));
      Ride denied = start;
      denied.bike.airTicks = 1;
      assert(!challenge(&denied));
      denied = start;
      denied.rival = start.s;
      assert(!challenge(&denied));
      denied = start;
      denied.s = length(k) - 22;
      denied.rival = denied.s + 4;
      assert(!challenge(&denied));
      Ride tuck = sprintPast(start, false, false), brake = sprintPast(start, false, true);
      assert(!awardJersey(&earned, &tuck) && !awardJersey(&earned, &brake));
      Ride won = sprintPast(start, true, false);
      Ride practice = won;
      practice.practice = 1;
      assert(!awardJersey(&earned, &practice) && !jerseyRank(&earned, k, direct));
      Ride red = won;
      red.duel.elapsed = GOLD_CHASE + 1;
      assert(awardJersey(&earned, &red) && jerseyRank(&earned, k, direct) == 1);
      assert(!awardJersey(&earned, &red));
      Ride gold = won;
      gold.duel.elapsed = GOLD_CHASE;
      assert(awardJersey(&earned, &gold) && jerseyRank(&earned, k, direct) == 2);
      assert(!awardJersey(&earned, &red));
      // As the guide returns to position, both lanes remain live.
      int steer = 0;
      for (int i = 0; i < 1200 && !canChallenge(&won); i++) {
        if (!(i % 10))
          steer = passInput(&won, false);
        won.crouch = 0;
        advance(&won, steer, true, false, false);
        assert(won.phase == RACING);
      }
      assert(challenge(&won) && won.duel.attempts == 2 && won.duel.wins == 1);
    }
  assert(!memcmp(&earned, &prefix, offsetof(RecordBook, jerseys)));
  assert(earned.jerseys == 0x0aaaaaaa);
  puts("Breakaway: 14 chases, timeouts, dropped riders, rematches and gold upgrades");
}
