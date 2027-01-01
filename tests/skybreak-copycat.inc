// Replay the same buttons a player uses. Each aerial begins at the
// automatic takeoff. Holding the rear brake keeps the whip off the ground.
enum { JUST_RIDE, WRONG_MOVE, MISSED_CATCH, MATCH, DOUBLE, MISS_SECOND };
static Ride copyLine(int route, int plan, bool output) {
  Ride r, checkpoint = {0};
  reset(&r, route, true);
  r.flow = r.copycat = 1;
  int air = 0, calls = 0, made = 0, pumps = 0;
  while (r.tick < 12000 && r.phase == RACING) {
    int want = copyMove(route, calls);
    assert(want == SPIN || want == WHIP || want == FLIP);
    int doMove = want;
    if (plan == WRONG_MOVE || (plan == MISS_SECOND && calls == 1))
      doMove = want == SPIN ? FLIP : SPIN;
    if (plan == JUST_RIDE)
      doMove = AIR;
    bool tap = air == 5 && (doMove == SPIN || doMove == FLIP);
    bool whip = doMove == WHIP && air >= 4 && air <= (plan == MISSED_CATCH ? 42 : 19);
    r.pulling = doMove == FLIP && air >= 5 && air < (plan == MISSED_CATCH ? 7 : 26);
    r.crouch = air == 26 && plan == DOUBLE;
    if (r.crouch)
      pump(&r);
    int dir = whip ? (calls & 1 ? 1 : -1) : 0;
    if (output)
      putchar(tap         ? (r.pulling ? 'F' : 'S')
              : r.pulling ? 'U'
              : r.crouch  ? 'P'
              : dir < 0   ? 'L'
              : dir       ? 'R'
                          : '.');
    advance(&r, dir, true, whip, tap);
    saveCheckpoint(&checkpoint, &r);
    if (air && !r.height) {
      bool match = doMove == want && (plan != MISSED_CATCH || doMove == SPIN);
      ++calls;
      made += match;
      pumps += match && plan == DOUBLE;
      assert(r.responseTicks && r.response == (match ? (plan == DOUBLE ? 2 : 1) : 0));
      if (!match)
        assert(!r.run);
    }
    assert(r.attempts == calls && r.matches == made && r.doubles == pumps);
    air = r.height ? air + 1 : 0;
  }
  if (output)
    putchar('\n');
  assert(r.phase == FIRST && r.attempts == copyTotal(route) && calls == r.cleared);
  assert(!r.points && !r.practice && checkpoint.practice && checkpoint.copycat);
  if (plan == DOUBLE)
    assert(r.matches == calls && r.doubles == calls && r.bestRun == calls && r.tricks && r.flips && r.whips);
  if (plan == MISS_SECOND)
    assert(r.matches == calls - 1 && r.run == calls - 2 && r.bestRun == r.run);
  return r;
}

static void checkCopycat(void) {
  RecordBook book = {0};
  book.flips[CROWNLINE][1] = 931;
  book.best[recordIndex(CLOUDSPIRE, FLOW_MODE)] = 13;
  RecordBook initial = book;
  for (int k = 0; k < ROUTES; ++k) {
    Ride coast = copyLine(k, JUST_RIDE, false);
    Ride wrong = copyLine(k, WRONG_MOVE, false);
    assert(!coast.matches && !wrong.matches && !storeCopy(&book, &wrong));
    copyLine(k, MISSED_CATCH, false);
    Ride partial = copyLine(k, MISS_SECOND, false);
    assert(storeCopy(&book, &partial));
    Ride full = copyLine(k, MATCH, false);
    assert(storeCopy(&book, &full));
    Ride extra = copyLine(k, DOUBLE, false);
    extra.practice = 1;
    assert(!storeCopy(&book, &extra));
    extra.practice = 0;
    extra.phase = FALL;
    assert(!storeCopy(&book, &extra));
    extra.phase = FIRST;
    assert(storeCopy(&book, &extra));
    assert(book.copy[k] == 257 * copyTotal(k));
    assert(!storeCopy(&book, &extra) && !storeCopy(&book, &full));
    assert(!memcmp(&book, &initial, offsetof(RecordBook, copy)));
  }
}
