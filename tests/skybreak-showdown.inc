// Reuse the actual three sets of taps on each steering model. The
// final rank shares four bits with 14 jersey ranks at the end of SRAM.
static void checkShowdown(void) {
  RecordBook book = {.jerseys = 0x05952586};
  for (int d = 0; d < 2; ++d) {
    Ride wins[DUELS] = {riverRace(d, 380, 27, 1, true), wireRace(d, 15, false), rainRace(d, true, false)};
    Ride lost[DUELS] = {riverRace(d, 0, 0, 0, true), wireRace(d, 0, false), rainRace(d, false, false)};
    Ride later = riverRace(d, d ? 945 : 973, d ? 26 : 22, 1, true);
    Showdown series = {0};
    assert(!scoreShowdown(&series, &book, &wins[0]) && !advanceShowdown(&series));
    for (int tier = 0; tier <= 4; ++tier) {
      RecordBook expected = book;
      int before = shellRank(&book, d);
      int opener = (tier + d) % DUELS;
      openShowdown(&series, opener, d);
      for (int round = 1; round <= DUELS; ++round) {
        int id = (round + opener - 1) % DUELS;
        assert(series.round == round && showdownRace(&series, round) == id);
        assert(!advanceShowdown(&series));
        const Ride *chosen = tier == 2 && id == RIVER_RUN                   ? &later
                             : (tier == 0 || tier == 4) && id != AFTER_RAIN ? &lost[id]
                             : tier == 1 && id == HIGH_WIRE                 ? &lost[id]
                                                                            : &wins[id];
        Showdown snapshot = series;
        assert(!scoreShowdown(&series, &book, &wins[(id + 1) % DUELS]));
        Ride invalid = *chosen;
        invalid.direct ^= 1;
        assert(!scoreShowdown(&series, &book, &invalid));
        invalid = *chosen;
        invalid.phase = FALL;
        assert(!scoreShowdown(&series, &book, &invalid));
        invalid = *chosen;
        invalid.practice = 1;
        assert(!scoreShowdown(&series, &book, &invalid));
        assert(!memcmp(&series, &snapshot, sizeof series));
        assert(!memcmp(&book, &expected, sizeof book));
        assert(scoreShowdown(&series, &book, chosen));
        assert(series.time[round - 1] == (chosen->phase == FIRST ? 1 : -1) * chosen->river.time);
        assert(!scoreShowdown(&series, &book, chosen));
        if (round < DUELS) {
          assert(!series.award && !series.upgrade && shellRank(&book, d) == before);
          assert(advanceShowdown(&series));
        }
      }
      int prize = tier == 4 ? 0 : tier;
      if (prize > before) {
        unsigned shift = 28 + 2 * d;
        expected.jerseys = (expected.jerseys & ~(3u << shift)) | ((uint32_t)prize << shift);
      }
      assert(series.award == prize && series.upgrade == (prize > before));
      assert(series.wins == (prize == 0 ? 1 : prize == 1 ? 2 : 3));
      assert(!memcmp(&expected, &book, sizeof book));
      if (tier == 3)
        printf("Showdown %s, sweep in %d ms, Eclipse helmet\n", d ? "direct" : "assisted", series.total);
      assert(advanceShowdown(&series));
      assert(series.round == 1 && !series.wins && !series.total && !series.award && !series.upgrade);
      assert(!series.time[0] && !series.time[1] && !series.time[2] && series.first == opener);
    }
  }
  assert(book.jerseys == 0xf5952586);
}
