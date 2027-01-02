// Use the same approach on all seven routes. The side of the bank, the
// grade of the landing and the speed into the turn vary between them.
enum { CLEAN_EXIT, NO_TURN, NO_LOAD, SKID_EXIT, AIM_OUT, REJUMP };
static Ride crossBank(int route, bool direct, int takeoff, int option) {
  Ride bike;
  reset(&bike, route, true);
  startTrail(&bike);
  bike.direct = direct;
  int side = bankSide(route), at = 128 + takeoff;
  int airborne = 0;
  for (int t = 1; t <= at + 130; t++) {
    bool catching = bike.transfer.roll || (bike.transfer.flight && bike.bike.span - bike.bike.airTicks <= 6);
    int steer = t <= 72                         ? 0
                : t <= 128                      ? side
                : t <= at                       ? -side
                : option == AIM_OUT             ? -side
                : catching && option != NO_TURN ? side
                                                : 0;
    bike.crouch = t > 72 && t <= at && option != NO_LOAD;
    if (t == at && option != NO_LOAD)
      assert(canTransfer(&bike));
    bool crash = option == SKID_EXIT && bike.transfer.roll == 2;
    bool hop = t == at || (option == REJUMP && bike.transfer.roll == 2);
    advance(&bike, steer, true, crash, hop);
    if (bike.transfer.flight) {
      assert(!bike.transfer.runs && bike.bike.airTicks > 0 && bike.height > 0);
      assert(fabsf(bike.height + bike.bankHeight - bike.bike.height) < .0011f);
      ++airborne;
    }
    if (bike.transfer.roll)
      assert(!bike.transfer.runs && !bike.bike.airTicks);
    if (bike.phase != RACING || bike.transfer.notice)
      break;
  }
  if (option == CLEAN_EXIT) {
    assert(airborne >= TRICK_FLIGHT && bike.phase == RACING);
    assert(bike.transfer.runs == 1 && bike.transfer.notice == TRANSFER_REPORT);
    assert(bike.transfer.turned >= 4 && bike.transfer.gain > 0 && bike.transfer.gain <= 2.35f);
    assert(bike.transfer.last >= TRANSFER_MIN && side * bike.slide > 0);
    assert(!bike.berm.pumps && !bike.rim.runs);
  }
  return bike;
}
static void checkTransfers(void) {
  // First legal jump is on the return from a high berm, never on the climb.
  const int takeoff[ROUTES][2] = {{7, 6}, {4, 10}, {6, 10}, {6, 8}, {4, 6}, {4, 6}, {9, 13}};
  RecordBook book = {0};
  assert(length(NARROWS) / 45 < TRANSFER_FIRST);
  assert(sizeof book == 6144);
  int best[ROUTES][2];
  for (int k = 0; k < ROUTES; ++k)
    for (int mode = 0; mode <= 1; ++mode) {
      Ride r = crossBank(k, mode, takeoff[k][mode], CLEAN_EXIT);
      assert(!transferRecord(&book, &r));
      r.practice = 1;
      assert(!storeTransfer(&book, &r));
      r.practice = 0;
      r.jump.id = 1;
      assert(!storeTransfer(&book, &r));
      r.jump.id = 0;
      r.phase = FALL;
      assert(!storeTransfer(&book, &r));
      r.phase = RACING;
      assert(storeTransfer(&book, &r));
      assert(!storeTransfer(&book, &r));
      best[k][mode] = (int)roundf(r.transfer.last * 100);
      assert(transferRecord(&book, &r) == best[k][mode]);
      r.transfer.last -= .01f;
      assert(!storeTransfer(&book, &r));
    }
  for (int option = NO_TURN; option <= REJUMP; ++option) {
    Ride r = crossBank(CROWNLINE, 0, 9, option);
    assert(!r.transfer.runs && !storeTransfer(&book, &r));
    if (option == AIM_OUT)
      assert(r.phase == FALL);
  }
  // A new Narrows race replaces all real gate stamps in that ghost.
  // It must leave both steering modes' records intact across every route.
  Recording line = {0};
  Ride race = {.route = NARROWS, .phase = FIRST, .tick = 12000};
  assert(storeRace(&book, &line, &race));
  for (int k = 0; k < ROUTES; k++)
    for (int mode = 0; mode <= 1; ++mode) {
      Ride route = {.route = k, .direct = mode};
      assert(transferRecord(&book, &route) == best[k][mode]);
    }
  printf("Bank transfers on all %d routes in both steering modes. Crownline %d cm. Save and failed landings "
         "checked.\n",
         ROUTES, best[CROWNLINE][0]);
}
