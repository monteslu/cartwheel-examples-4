// Digital steering only. Aim just inside the poles, then centre the
// bars so the test also exercises tyre drag and the steering assist.
static Ride trapLine(int id, int direct, bool tuck, bool straight) {
  Ride r;
  startTrap(&r, id);
  r.direct = direct;
  assert(r.phase == RACING && r.trail && !r.river.active && r.trap.id == id);
  assert(r.s == speedTraps[id - 1].start);
  while (r.phase == RACING) {
    assert(!canChallenge(&r) && r.tick < 1300);
    int n = r.trap.passed;
    assert(n < TRAP_BEAMS);
    Beam gate = speedTraps[id - 1].beams[n];
    assert(gate.line - gate.radius >= -trailEdge(r.route, gate.s));
    assert(gate.line + gate.radius <= edge(r.route, gate.s));
    float seconds = (gate.s - r.s) / fmaxf(.1f, r.speed);
    float target = seconds < .56f ? .925f * gate.line : 0;
    float aim = target - r.x - .22f * r.slide;
    float wheel = straight || fabsf(aim) <= .113f ? 0 : copysignf(1, aim);
    float x = r.x, s = r.s, v = r.bike.speed;
    r.crouch = tuck;
    advance(&r, wheel, true, false, false);
    assert(isfinite(r.bike.speed) && r.bike.speed >= 0);
    if (r.trap.passed != n) {
      assert(r.trap.passed == n + 1 && s < gate.s && r.s >= gate.s);
      float f = (gate.s - s) / (r.s - s);
      float offset = fabsf(x + (r.x - x) * f - gate.line) - gate.radius;
      assert(fabsf(offset - r.trap.miss) < .0001f);
      if (r.trap.passed == TRAP_BEAMS)
        assert(fabsf(r.trap.exitSpeed - 360 * (v + (r.bike.speed - v) * f)) <= .51f);
    }
  }
  return r;
}
static void checkTraps(void) {
  assert(length(CATHEDRAL) / 45 < TRAP_FIRST);
  RecordBook book = {0}, expected = {0};
  // Keep non-zero sentinels in every older event and recording.
  memset(&book, 0x2a, sizeof book);
  for (int j = TRAP_FIRST; j < FLIP_STAMPS; ++j)
    book.flips[CATHEDRAL][j] = 0;
  expected = book;
  for (int id = 1; id <= TRAPS; id++) {
    Ride wrong = trapLine(id, 0, true, true);
    assert(!cleanTrap(&wrong) && wrong.phase == SECOND && wrong.trap.passed == TRAP_BEAMS);
    assert(wrong.trap.hits < TRAP_BEAMS && !storeTrap(&book, &wrong));
    for (int direct = 0; direct < 2; direct++) {
      Ride slow = trapLine(id, direct, false, false), fast = trapLine(id, direct, true, false);
      assert(cleanTrap(&slow) && cleanTrap(&fast));
      assert(fast.phase == FIRST && slow.phase == FIRST && fast.tick < slow.tick);
      assert(slow.trap.exitSpeed < speedTraps[id - 1].target * 100);
      assert(fast.trap.exitSpeed >= speedTraps[id - 1].target * 100);
      assert(trapRecord(&book, &fast) == 0);
      fast.practice = 1;
      assert(!storeTrap(&book, &fast));
      fast.practice = 0;
      assert(storeTrap(&book, &slow) && storeTrap(&book, &fast));
      assert(!storeTrap(&book, &slow) && !storeTrap(&book, &fast));
      assert(!storeTrail(&book, &fast) && !storeTrailStreak(&book, &fast) && !storeRiver(&book, &fast));
      assert(trapRecord(&book, &fast) == fast.trap.exitSpeed);
      expected.flips[CATHEDRAL][55 + 2 * (id - 1) + direct] = fast.trap.exitSpeed;
      assert(memcmp(&book, &expected, sizeof book) == 0);
      printf("Speed Trap %s %s: %.2f upright, %.2f tucked, %d gates\n", speedTraps[id - 1].name,
             direct ? "direct" : "assisted", .01 * slow.trap.exitSpeed, .01 * fast.trap.exitSpeed,
             fast.trap.hits);
    }
  }
  Ride spill;
  startTrap(&spill, 1);
  while (spill.phase == RACING && spill.tick < 300)
    advance(&spill, -1, true, false, false);
  assert(spill.phase == FALL && !storeTrap(&book, &spill));
  Recording rec = {0};
  Ride race;
  reset(&race, CATHEDRAL, true);
  race.phase = FIRST;
  race.tick = 1400;
  assert(storeRace(&book, &rec, &race));
  assert(!memcmp(book.flips[CATHEDRAL] + TRAP_FIRST, expected.flips[CATHEDRAL] + TRAP_FIRST,
                 TRAPS * 2 * sizeof(uint16_t)));
}
