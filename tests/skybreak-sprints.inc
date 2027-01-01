#include "../games/skybreak/src/pacer.inc"

static void checkSprints(int output) {
  RecordBook book = {0};
  Pacer pace = {0};
  assert(offsetof(RecordBook, flips) == 5156 && offsetof(RecordBook, copy) == 6052);
  assert(offsetof(RecordBook, trail) == 6068 && offsetof(RecordBook, trailStreak) == 6096);
  assert(offsetof(RecordBook, direct) == 6112);
  assert(offsetof(RecordBook, jerseys) == 6140 && sizeof(RecordBook) == 6144);
  for (int k = 0; k < ROUTES; ++k) {
    book.cup[k] = cupFinish(k, 0);
    book.best[recordIndex(k, RACE_MODE)] = 3210;
    for (int n = 1; n <= SPRINTS; ++n) {
      int start = sprintStart(k, n);
      assert(start >= 0 && start + SPRINT_LENGTH < length(k));
      assert(!voidAt(k, start) && !voidAt(k, start + SPRINT_LENGTH));
      chartSprint(&pace, k, n);
      assert(pace.finish > 500 && pace.finish < 840);
      assert(pace.tape[0].s == start);
      assert(sprintMedal(0, pace.finish) == 0);
      assert(sprintMedal(pace.finish, pace.finish) == 3);
      assert(sprintMedal(pace.finish + 1, pace.finish) == 2);
      assert(sprintMedal(pace.finish + 54, pace.finish) == 2);
      assert(sprintMedal(pace.finish + 55, pace.finish) == 1);
      // The slower run is a valid bronze. A pedal-only gold time can
      // be beaten by timing a fresh landing input after every jump.
      for (int run = 0; run < 3; run++) {
        Ride r;
        reset(&r, k, true);
        startSprint(&r, n);
        assert(!storeSprint(&book, &r));
        while (r.phase == RACING && r.tick < 1600) {
          int steer = sprintSteer(&r);
          int push = run == 2 && r.height && r.lift < 0 && !r.pumpReady;
          if (push)
            pump(&r);
          if (output && run == 2)
            putchar("L.Rl_r"[steer + 1 + 3 * push]);
          if (run == 1) {
            assert(pace.tape[r.tick].s == r.s);
            assert(fabsf(sprintDelta(&pace, &r)) < .0001f);
          }
          r.crouch = push;
          advance(&r, steer, run > 0, false, false);
        }
        if (output && run == 2)
          putchar(10);
        assert(r.phase == FIRST && r.gates == SPRINT_GATES);
        assert(r.autoJumps > 0 && r.cleared == r.autoJumps);
        int ticks = sprintTime(&r);
        assert(r.tick == ticks);
        assert(run == 0 ? ticks > pace.finish + 54 : run == 1 ? ticks == pace.finish : ticks < pace.finish);
        assert(fabsf(sprintDelta(&pace, &r) - (ticks - pace.finish) / 60.f) < .0001f);
        Ride practice = r;
        practice.practice = 1;
        assert(!storeSprint(&book, &practice));
        assert(!storeRace(&book, &current, &r));
        assert(!storeRound(&book, &r));
        assert(storeSprint(&book, &r));
        assert(!storeSprint(&book, &r));
        --r.gates;
        assert(sprintTime(&r) == ticks + 30);
        assert(!storeSprint(&book, &r));
        assert(book.sprints[k][n - 1] == ticks);
      }
      Ride spill;
      reset(&spill, k, true);
      startSprint(&spill, n);
      while (spill.phase == RACING && spill.tick < 180)
        advance(&spill, -bankSide(k), true, false, false);
      assert(spill.phase == FALL && !storeSprint(&book, &spill));
    }
    assert(book.cup[k] == (unsigned)cupFinish(k, 0));
    assert(book.best[recordIndex(k, RACE_MODE)] == 3210);
  }
  if (!output)
    printf("%d sprints, gold beaten on every section, fall and practice excluded\n", ROUTES * SPRINTS);
}
