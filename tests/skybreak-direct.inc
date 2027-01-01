// There is no route preview or knowledge of the corners in this rider.
// Correct errors with ordinary ten-frame D-pad taps. Jump and pump are
// independent of steering. Put the takeoff on the first Crownline lip.
static Ride directDescent(int k, bool output) {
  Ride r;
  reset(&r, k, true);
  startTrail(&r);
  r.direct = 1;
  int steer = 0;
  while (r.phase == RACING && r.tick < 45000) {
    if (r.tick % 10 == 0) {
      float error = r.x + .212f * r.slide;
      steer = error > .307f ? -1 : error < -.307f ? 1 : 0;
    }
    int air = r.bike.airTicks;
    bool jump = k == CROWNLINE && r.tick == 446;
    bool down = air && r.lift < 0 && r.bike.span - air == 13 && r.bike.span >= TRICK_FLIGHT;
    if (down)
      pump(&r);
    r.crouch = down;
    if (output) {
      // Three possible lateral inputs for each of pedal, pump and jump.
      const char *buttons = jump ? "A^B" : down ? "l_r" : "L.R";
      putchar(buttons[steer + 1]);
    }
    advance(&r, steer, true, false, jump);
    assert(fabsf(r.x) < .64f);
  }
  if (output)
    putchar('\n');
  assert(r.phase == FIRST && r.direct && r.trail);
  if (k == CROWNLINE)
    assert(r.longest >= 10 && r.jumps >= 25 && r.pumps >= 19);
  return r;
}
static void checkDirect(void) {
  RecordBook saved = {0};
  for (int k = 0; k < ROUTES; k++) {
    // Merely pedalling no longer keeps the front tyre in the rut.
    Ride coast;
    reset(&coast, k, true);
    startTrail(&coast);
    coast.direct = 1;
    while (coast.phase == RACING && coast.tick < 3700)
      advance(&coast, 0, true, false, false);
    assert(coast.phase == FALL && !coast.missedGap && coast.tick > 120);
    assert(!storeTrail(&saved, &coast) && !storeTrailStreak(&saved, &coast));
    Ride result = directDescent(k, false);
    saved.trail[k] = 8802;
    saved.trailStreak[k] = 13;
    RecordBook old = saved;
    result.practice = 1;
    assert(!storeTrail(&saved, &result) && !storeTrailStreak(&saved, &result));
    result.practice = 0;
    assert(storeTrail(&saved, &result) && !storeTrail(&saved, &result));
    assert(storeTrailStreak(&saved, &result) == (result.longest > 0));
    assert(!storeTrailStreak(&saved, &result));
    assert(trailTime(&saved, &result) == result.tick && trailRecord(&saved, &result) == result.longest);
    result.tick -= 10;
    assert(storeTrail(&saved, &result));
    result.longest++;
    assert(storeTrailStreak(&saved, &result));
    assert(trailTime(&saved, &result) == result.tick && trailRecord(&saved, &result) == result.longest);
    assert(!memcmp(&old, &saved, offsetof(RecordBook, direct)));
    result.direct = 0;
    assert(trailTime(&saved, &result) == 8802 && trailRecord(&saved, &result) == 13);
  }
}
