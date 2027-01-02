// Blue has a narrower, moving wake. Drive all four roads from their
// real starts, release on the first cyan frame, and keep racing after
// the pass. No pack state or charge is injected into the rider.
static void passBlue(int mode, int hold, int direction, int duration) {
  Race r;
  raceClass(&r, mode);
  int steer = 0, leave = 0;
  bool slide = false;
  while (r.phase == RIDING && r.ticks < REPLAY_LIMIT) {
    if (r.ticks % 6 == 0)
      steer = mode == HIGH_PASS ? (int)passChoice(&r, 7, &slide)
                                : (int)raceAim(&r, mode == OPEN ? 1.4f : 1.1f, 0, false, &slide);
    if (r.sling.phase == IN_RANGE && !leave)
      leave = r.ticks;
    int pull = r.ticks >= hold && !leave && !slide;
    int out = leave && r.ticks - leave < duration;
    rideKeys(&r, out ? direction : steer, riderKeys(true, slide) | (pull ? PULL_IN : 0));
    assert(r.sling.phase != WIDE_PASS);
    if (r.sling.phase == CLEAR_PASS)
      assert(r.sling.rider == 0 && r.sling.bonus >= 250);
  }
  assert(leave >= hold + LOAD_TICKS && r.phase == WON);
  assert(r.sling.won == 1 && r.sling.driven == 1 && r.sling.swept == 1);
}

// Drive both passes on the exact six-tick Pack line used by romdev.
// Borrowing an actual run here also tests both sides of the pressure
// bit in the same replay, across a checkpoint in the second wake.
static void slingshots(const Recording *ordinary) {
  passBlue(OPEN, 540, -1, 6);
  passBlue(PRO, 810, 1, 18);
  passBlue(SQUALL, 594, 1, 6);
  passBlue(HIGH_PASS, 648, 1, 24);

  static Recording tape;
  Race r;
  raceClass(&r, PACK);
  float impulse = 0, reach = 0, fold = 0;
  int events = 0;
  for (int tick = 0; tick < ordinary->length && r.phase == RIDING; tick++) {
    int i = tick / 6;
    float steer = ordinary->steer[tick];
    uint8_t keys = ordinary->buttons[tick];
    if (i < 7 || (i >= 153 && i < 165)) {
      assert(!(keys & HAND_SLIDE));
      keys |= PULL_IN;
    }
    if (i == 7)
      steer = -1;
    if (i >= 165 && i < 170)
      steer = 1;
    Race before = r;
    recordRide(&tape, &r, steer, keys);
    const Sling *p = &r.sling;
    assert(p->load >= 0 && p->load <= LOAD_TICKS);
    assert(p->fold >= 0 && p->fold <= 1 && p->rush >= 0 && p->rush <= 1);
    assert((p->swept & before.sling.swept) == before.sling.swept);
    assert((p->driven & before.sling.driven) == before.sling.driven);
    if (p->phase == IN_RANGE)
      assert(p->load == LOAD_TICKS && p->gap >= 1.16f);
    if (p->phase == ALONGSIDE) {
      assert(p->driven & (1 << p->rider));
      if (!p->ticks)
        assert(p->impulse > 0);
    }
    if (p->won > before.sling.won) {
      assert(before.sling.phase == ALONGSIDE && p->phase == CLEAR_PASS);
      assert(p->bonus == (p->won == 1 ? 1125 : 1250));
      assert(p->gap < -.97f && r.event == SLINGSHOT && tape.event[tick] == SLINGSHOT);
      events++;
    }
    impulse = fmaxf(impulse, p->rush);
    reach = fmaxf(reach, p->launch);
    fold = fmaxf(fold, p->fold);
  }
  assert(r.phase == WON && r.ticks == 1245 && r.points == 9225 && events == 2);
  assert(r.sling.swept == 12 && r.sling.driven == 12 && r.sling.won == 2);
  assert(impulse > .87f && reach > .69f && fold > .98f);
  for (int t = tape.length; t >= 0; t -= 51) {
    Race v;
    seekRide(&tape, &v, t, NULL);
    while (playRide(&tape, &v)) {
    }
    sameRun(&r, &v);
  }
  Race held;
  seekRide(&tape, &held, 42, NULL);
  assert(held.sling.phase == IN_RANGE && held.sling.rider == 3);
  Race used = held;
  used.sling.driven |= 1 << 3;
  for (int n = 0; n < 15; n++)
    assert(playRide(&tape, &used));
  assert(used.sling.phase == ALONGSIDE && !used.sling.impulse && !used.sling.launch);
  for (int n = 0; n < 76 && held.sling.phase == IN_RANGE; n++)
    rideKeys(&held, ordinary->steer[held.ticks], PULL_IN);
  assert(held.sling.phase == WIDE_PASS && held.sling.fault == SLING_TOO_CLOSE && held.sling.locked);
  assert(!held.sling.won && !held.sling.driven);
  Race early;
  seekRide(&tape, &early, 16, NULL);
  rideKeys(&early, 0, HOLD_TUCK);
  assert(early.sling.phase == WIDE_PASS && early.sling.fault == SLING_TOO_SOON && !early.sling.won);
  Race braking;
  seekRide(&tape, &braking, 36, NULL);
  rideKeys(&braking, 0, AIR_BRAKE);
  assert(braking.sling.phase == WIDE_PASS && braking.sling.fault == SLING_STOPPED);
  Race missed;
  seekRide(&tape, &missed, 36, NULL);
  for (int n = 0; n < ESCAPE_TICKS + 2; n++)
    rideKeys(&missed, 0, HOLD_TUCK);
  assert(missed.sling.phase == WIDE_PASS && missed.sling.fault == SLING_OUT_OF_LINE && !missed.sling.driven);
  Race skipped;
  raceClass(&skipped, PACK);
  skipped.sling.swept = 15;
  for (int n = 0; n < 30; n++)
    rideKeys(&skipped, ordinary->steer[n], PULL_IN);
  assert(skipped.sling.phase == FREE_AIR && skipped.sling.rider == -1);
  for (int mode = OPEN; mode < CLASSES; mode++) {
    Race rolling;
    raceClass(&rolling, mode);
    for (int n = 0; n < 38; n++) {
      rideKeys(&rolling, 0, solo(&rolling) ? PULL_IN : (HAND_SLIDE | 0xf0));
      assert(!rolling.sling.phase && !rolling.sling.load && !rolling.sling.driven);
    }
  }
  // A learner gets the same first right-hander and all four rivals.
  // Ticks advance only every other frame until the skill is complete.
  assert(recordGuide(&tape, SLING_PASS) == 0 && tape.length == 150);
  Race demo;
  seekRide(&tape, &demo, 150, NULL);
  assert(demo.mode == PACK && demo.sling.won == 1 && demo.sling.swept == 8 && demo.points == 2125);
  Drill lesson = {0};
  for (int n = 0; n < 5; n++) {
    startDrill(&lesson, &tape, SLING_PASS, 0, NULL);
    for (int k = 0; k < COUNT_IN; k++)
      assert(!drillStep(&lesson, &tape, 0, 0));
    assert(lesson.state == IN_CONTROL && !lesson.run.ticks && lesson.tries == n + 1);
    for (int k = 0; k < 420 && lesson.state == IN_CONTROL; k++) {
      int t = lesson.run.ticks;
      float steer = t < tape.length ? tape.steer[t] : 0;
      int keys = t < tape.length ? tape.buttons[t] : HOLD_TUCK;
      if (!n)
        keys = HOLD_TUCK;
      if (n == 1 && t >= 11)
        keys = HOLD_TUCK;
      if (n == 2)
        keys = PULL_IN;
      if (n == 3)
        keys &= ~HAND_SLIDE;
      bool moved = drillStep(&lesson, &tape, steer, keys);
      assert(moved == (k & 1));
    }
    assert(lesson.state == (n < 4 ? TRY_AGAIN : COMPLETED));
    if (n == 4) {
      Race pass;
      seekRide(&tape, &pass, 114, NULL);
      sameRun(&pass, &lesson.run);
      assert(lesson.run.sling.won == 1 && lesson.run.sling.swept == 8);
    } else
      assert(!lesson.run.sling.won);
  }
  fprintf(stderr, "Slingshot: two passes on opposite sides in %d ticks, %d points\n", r.ticks, r.points);
}
