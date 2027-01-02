// Follow a real, six-tick controller trace across all four beams.
// A late attack on the last rider comes down to one frame.
static void cutIntegrity(const Race *r) {
  assert(cleanKnockout(r));
  Race bad = *r;
  bad.ko.split[1] = bad.ko.split[0];
  assert(!cleanKnockout(&bad));
  bad = *r;
  bad.ko.retired = 0;
  assert(!cleanKnockout(&bad));
  bad = *r;
  bad.ko.out[3] = bad.ko.out[1];
  assert(!cleanKnockout(&bad));
  bad = *r;
  bad.ko.place[2] = 3;
  assert(!cleanKnockout(&bad));
  bad = *r;
  bad.ko.decision[0] = r->ko.split[0] - 1;
  assert(!cleanKnockout(&bad));
  bad = *r;
  bad.ko.margin[3] = NAN;
  assert(!cleanKnockout(&bad));
  bad = *r;
  bad.phase = BEATEN;
  assert(!cleanKnockout(&bad));
  bad = *r;
  bad.phase = SHOULDER;
  assert(!cleanKnockout(&bad));
  bad = *r;
  bad.ko.cut = 2;
  assert(!cleanKnockout(&bad));
}
// Take Mint on the opening right, then drive the original Knockout
// line. Full slide pressure reuses the trigger bit during a slide.
// All four cuts must still be legal, with no second pass invented.
static void passBeforeCut(const Recording *line) {
  Race r;
  raceClass(&r, KNOCKOUT);
  for (int t = 0; r.phase == RIDING && t < line->length; ++t) {
    uint8_t keys = line->buttons[t];
    if (t < 40)
      keys |= PULL_IN;
    else if (keys & HAND_SLIDE)
      keys = jamKeys(HOLD_TUCK, 1);
    float steer = t >= 40 && t < 52 ? -1 : line->steer[t];
    rideKeys(&r, steer, keys);
    if (r.sling.rider >= 0 && r.sling.phase == FREE_AIR)
      assert(!(r.ko.retired & (1 << r.sling.rider)));
    if (r.ticks == 130)
      assert(r.sling.phase == CLEAR_PASS && r.sling.bonus == 750);
  }
  assert(r.sling.won == 1 && r.sling.swept == 8 && r.sling.driven == 8);
  assert(r.ticks == 2552 && r.points == 8800 && cleanKnockout(&r));
}

static void cutLine(int n, bool print, int *out, int *wins) {
  static Recording tape;
  Race r;
  raceClass(&r, KNOCKOUT);
  assert(inPack(&r) && !solo(&r) && !motorRoad(&r) && r.s == 0 && r.pack.rank == 5);
  float offset = (n % 16 - 8) * .275f;
  float level = 8.48f + (n / 16 % 7) * .41f;
  int duration = 13 + n / 112 * 5;
  int changes = 0, taps = 0;
  bool record = n == 247;
  while (r.phase == RIDING && r.ticks < REPLAY_LIMIT) {
    float bend = curve(r.s + r.speed * .125f) * r.speed * r.speed;
    float line = .62f * tanhf(57 * curve(r.s + 9)) + offset;
    float steer = (.745f * bend + 8 * (line - r.x) - 2.054f * r.vx) / 10.4f;
    int axis = (steer > .261f) - (steer < -.261f);
    bool slide = r.drift ? r.drift <= duration : fabsf(bend) > level && r.s >= r.awardAt;
    if (print && record)
      printf("%d %d\n", axis, slide);
    for (int j = 0; j < 6 && r.phase == RIDING; j++) {
      Race before = r;
      if (record)
        recordRide(&tape, &r, axis, riderKeys(true, slide));
      else
        ride(&r, axis, true, slide);
      changes += before.pack.rank != r.pack.rank;
      assert(r.carve.tap >= 0 && r.carve.tap <= 1);
      if (r.carve.tap > .12f) {
        taps++;
        const Repair *p = repairAt(r.s);
        assert(p);
        float u = r.x - p->lane;
        float v = r.s - p->station - p->skew * u;
        assert(fabsf(fminf(p->width - fabsf(u), p->length - fabsf(v))) < 1.21f);
        assert(r.carve.spring > .714f * before.carve.spring - .061f * before.carve.pump);
      }
      assert((r.ko.retired & before.ko.retired) == before.ko.retired);
      assert(r.ko.safe >= before.ko.safe && r.ko.cut >= before.ko.cut);
      assert(r.ko.cut <= CUTS && r.ko.safe <= CUTS);
      for (int i = 0; i < PACK_RIVALS; i++) {
        const PackRider *a = before.pack.member + i, *b = r.pack.member + i;
        assert(b->s > a->s && b->pose.rolling > a->pose.rolling);
        assert(b->easeOff >= a->easeOff && b->easeOff <= 1);
        assert(fabsf(b->x - a->x) < .109f && fabsf(b->x) < 3.61f);
        if (b->easeOff > 0)
          assert(before.ko.retired & (1 << i));
        for (int k = i + 1; k <= PACK_RIVALS; k++) {
          float x = (k == LOCAL_RIDER ? r.x : r.pack.member[k].x) - b->x;
          float s = (k == LOCAL_RIDER ? r.s : r.pack.member[k].s) - b->s;
          assert(hypotf(x, s) > 1.02f);
        }
      }
      if (r.ko.safe > before.ko.safe) {
        int k = r.ko.safe - 1;
        assert(r.ko.split[k] == r.ticks && before.s < beams[k] && r.s >= beams[k]);
        assert(r.ko.place[k] <= CUTS - k);
      }
      if (r.ko.cut > before.ko.cut) {
        int k = r.ko.cut - 1;
        int id = r.ko.out[k];
        assert(r.ko.retired == (before.ko.retired | (1 << id)));
        assert(r.ko.decision[k] == r.ticks);
        if (id == LOCAL_RIDER)
          assert(r.phase == BEATEN && r.ko.margin[k] <= 0 && r.ko.place[k] == PACK_RIVALS + 1 - k);
        else
          assert(r.ko.margin[k] >= 0);
      }
    }
  }
  assert((r.phase == WON) == cleanKnockout(&r));
  if (r.phase == BEATEN)
    out[r.ko.cut - 1]++;
  if (r.phase == WON)
    (*wins)++;
  if (!record)
    return;
  fprintf(stderr, "Knockout %d ticks, %d points, %d changes, gaps %.3f/%.3f/%.3f/%.3f\n", r.ticks, r.points,
          changes, r.ko.margin[0], r.ko.margin[1], r.ko.margin[2], r.ko.margin[3]);
  assert(taps >= 10 && taps < 38);
  cutIntegrity(&r);
  passBeforeCut(&tape);
  assert(r.ticks == 2553 && changes >= 12 && r.ko.margin[3] < .05f);
  for (int k = 0; k < CUTS; k++) {
    int tick = r.ko.decision[k];
    Race a, b;
    seekRide(&tape, &a, tick, NULL);
    seekRide(&tape, &b, tick - 1, NULL);
    assert(a.ko.cut == k + 1 && b.ko.cut == k);
    assert(playRide(&tape, &b));
    sameRun(&a, &b);
    Drill d = {.cut = k + 1};
    startDrill(&d, &tape, OWN_RUN, r.ko.split[k] - 240, NULL);
    for (int i = 0; i < COUNT_IN; i++)
      drillStep(&d, &tape, 0, 0);
    while (d.state == IN_CONTROL) {
      int t = d.run.ticks;
      drillStep(&d, &tape, tape.steer[t], tape.buttons[t]);
    }
    assert(d.state == COMPLETED && d.run.ticks == r.ko.split[k]);
    startDrill(&d, &tape, OWN_RUN, r.ko.split[k] - 240, NULL);
    while (d.state == COUNTDOWN || d.state == IN_CONTROL)
      drillStep(&d, &tape, 0, AIR_BRAKE);
    assert(d.state == TRY_AGAIN);
  }
}
// Same steering policy and line, different slide pressure. A shallow
// check saves speed down the middle. Taking the outside of the right
// bend needs the full grip of a planted hand to stay in the race.
static bool pressureLine(bool outside, float pressure) {
  float target = outside ? .3759504f : -.2665906f;
  int cadence = outside ? 11 : 13;
  int length = outside ? 24 : 15;
  float limit = outside ? 10.07f : 8.27f;
  Race r;
  raceClass(&r, KNOCKOUT);
  while (r.phase == RIDING && r.ticks < REPLAY_LIMIT) {
    float bend = curve(r.s + r.speed * .129f) * r.speed * r.speed;
    float line = .67f * tanhf(55 * curve(r.s + 9)) + target;
    float turn = (.739f * bend + 7.4f * (line - r.x) - 2.31f * r.vx) / 10.3f;
    bool slide = r.drift ? r.drift <= length : fabsf(bend) > limit && r.s >= r.awardAt;
    for (int i = 0; i < cadence && r.phase == RIDING; i++)
      rideKeys(&r, turn, jamKeys(HOLD_TUCK, slide ? pressure : 0));
  }
  assert(r.phase == BEATEN || cleanKnockout(&r));
  return r.phase == WON;
}

static void knockoutRuns(bool print) {
  assert(pressureLine(false, .53f));
  assert(!pressureLine(false, 1));
  assert(!pressureLine(true, .53f));
  assert(pressureLine(true, 1));
  // Patches can be excavated or raised and cross each lane at
  // distinct stations. Every surveyed lip fits the road panel search.
  int patches = 0, sunken = 0;
  const Repair *previous = NULL;
  for (int s = PASS_START; s <= FINISH; s++) {
    const Repair *p = repairAt(s);
    if (!p || p == previous)
      continue;
    if (previous)
      assert(p->station - previous->station > 22);
    assert(p->width * fabsf(p->skew) + p->length < 10);
    assert(repairHeight(p->station, p->lane) == p->lift);
    float u = p->width * .66f;
    float s0 = p->station + p->skew * u + p->length;
    assert(fabsf(repairHeight(s0, p->lane + u) - .5f * p->lift) < .00001f);
    assert(repairHeight(s0 + .5f, p->lane + u) == 0);
    assert(repairHeight(p->station, p->lane - p->width - .6f) == 0);
    if (p->lift < 0)
      sunken++;
    previous = p;
    patches++;
  }
  assert(patches == 24 && sunken == 7);
  for (int i = -600; i <= -440; i++)
    assert(!repairAt(i));
  int out[CUTS] = {0}, wins = 0;
  cutLine(247, print, out, &wins);
  for (int i = 0; i < 52; i++)
    cutLine((i * 29 + 7) % 336, false, out, &wins);
  fprintf(stderr, "Knockout won %d. Cut at %d/%d/%d/%d\n", wins, out[0], out[1], out[2], out[3]);
  assert(wins > 2);
  for (int i = 0; i < CUTS; i++)
    assert(out[i]);
}
