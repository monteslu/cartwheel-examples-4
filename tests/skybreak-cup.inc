// Replay real inputs through the same 60 Hz simulation used in the cart.
// Lower case means a tucked rider. A run needs no manual jumps.
static Ride cupRun(int k, int tucked, int output) {
  Ride r, saved = {0};
  Recording line = {0};
  reset(&r, k, true);
  startCup(&r);
  int changes = 0;
  while (r.phase == RACING && r.tick < 12000) {
    // Leave the crouch briefly on landing to recover steering.
    static const int steerFor[ROUTES] = {15, 12, 15, 9, 12, 3, 12};
    float d = 45 * r.marker - r.s;
    float aim = .87f * (k % 3 == 2 ? .62f : 1) * gate(k, r.marker) * fmaxf(0, 1 - fmaxf(0, d - 3) / 16);
    float error = aim - r.x - .23f * r.slide;
    int steer = (error > .09f) - (error < -.09f);
    int low = tucked && (r.tick < 120 || fmodf(r.s + 32, 45) >= steerFor[k]);
    if (output)
      putchar("L.Rl_r"[steer + 1 + 3 * low]);
    if (low && !r.crouch)
      pump(&r);
    r.crouch = low;
    Ride before = r;
    advance(&r, steer, true, false, false);
    if (r.place != before.place)
      ++changes;
    recordCrossing(&line, &r);
    saveCheckpoint(&saved, &r);
    assert(!line.count && r.place >= 1 && r.place <= FIELD);
    for (int i = 0; i < OPPONENTS; i++) {
      Competitor b = r.pack[i];
      float step = b.s - before.pack[i].s;
      assert(step >= 0 && step < .56f);
      assert(fabsf(b.x - before.pack[i].x) < .29f);
      int up = bankSide(k);
      assert(b.x * up >= -downhillEdge(k, b.s) && b.x * up <= edge(k, b.s));
      if (fabsf(b.s - r.s) < 1.f)
        assert(fabsf(b.x - r.x) > .64f);
      for (int j = 0; j < i; j++)
        assert(fabsf(b.s - r.pack[j].s) > 2.6f);
      assert((r.tick < cupFinish(k, i)) == (b.s < length(k)));
      assert(cupPlace(k, cupFinish(k, i)) + 1 == cupPlace(k, cupFinish(k, i) + 1));
      if (fabsf(rivalAir(k, b.s)) < 1 && fabsf(rivalAir(k, before.pack[i].s)) < 1)
        assert(b.space == before.pack[i].space);
      if (k == CROWNLINE && i == 0 && tucked && r.tick >= 140 && r.tick <= 172)
        assert(cupMove(&r, i) == FLIP && courseRun(k, b.s) - courseRun(k, r.s) > 5);
      if (!b.space || fabsf(rivalAir(k, b.s)) >= 1)
        assert(cupMove(&r, i) == AIR);
    }
  }
  if (output)
    putchar('\n');
  assert(r.s >= length(k) && r.tick < 12000 && r.autoJumps && r.autoJumps == r.cleared);
  assert(saved.cup && saved.practice && saved.tick > 0);
  assert(r.place == cupPlace(k, r.tick));
  assert(!storeRace(&records, &line, &r));
  if (tucked)
    assert(r.phase == FIRST && r.place == 1 && r.passes && changes >= 3);
  else
    assert(r.phase == SECOND && r.place > 1);
  return r;
}
static void checkCup(int output) {
  RecordBook book = {0};
  book.best[0] = 2112;
  book.time[0] = 2112;
  // Earlier bests and the entire ghost table must survive all seven rounds.
  RecordBook previous = book;
  int total = 0;
  for (int k = 0; k < ROUTES; k++) {
    Ride lost;
    reset(&lost, k, true);
    startCup(&lost);
    while (lost.phase == RACING && lost.tick < 600)
      advance(&lost, -bankSide(k), true, false, false);
    assert(lost.phase == FALL && !storeRound(&book, &lost));
    Ride slow = cupRun(k, 0, 0);
    assert(storeRound(&book, &slow));
    Standings midway = standings(book.cup);
    assert(midway.rounds == k + 1 && midway.points[0] == total + cupPoints(slow.place));
    Ride won = cupRun(k, 1, output);
    won.practice = 1;
    assert(!storeRound(&book, &won) && book.cup[k] == (unsigned)slow.tick);
    won.practice = 0;
    assert(storeRound(&book, &won));
    assert(!storeRound(&book, &slow) && !storeRound(&book, &won));
    Standings board = standings(book.cup);
    total += 10;
    assert(board.rounds == k + 1 && board.points[0] == total && board.wins[0] == k + 1 &&
           board.order[0] == 0);
    assert(!memcmp(&book, &previous, 5072));
    int sum = 0, seen = 0;
    for (int j = 0; j < FIELD; j++) {
      int rider = board.order[j];
      assert(!(seen & (1 << rider)));
      seen |= 1 << rider;
      if (j)
        assert(board.points[board.order[j - 1]] >= board.points[rider]);
      sum += board.points[rider];
    }
    assert(sum == (k + 1) * 20);
    if (!output)
      printf("Cup %d place %d in %d, win %d, %d points\n", k, slow.place, slow.tick, won.tick, total);
  }
}
