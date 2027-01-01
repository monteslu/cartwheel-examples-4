// Each trigger time gives a different interval in which to open up.
// Follow the same assisted jump as a player holding Pedal in Flow.
static Ride trickTrial(int course, int delay, int catchAt, bool pressDown, bool secondTap) {
  Ride r;
  reset(&r, course, true);
  r.flow = 1;
  int launch = 0;
  float last = 0;
  Recording log = {0};
  float pitch[600] = {0};
  for (; r.tick < 599 && r.phase == RACING;) {
    int air = launch ? r.tick - launch + 1 : 0;
    r.pulling = air >= delay && air < catchAt;
    if (pressDown && air == catchAt)
      pump(&r);
    advance(&r, 0, true, false, air == delay || (secondTap && air == delay + 4));
    assert(!r.spin && !r.peakKick);
    r.flow = 0;
    recordCrossing(&log, &r);
    r.flow = 1;
    if (r.flip) {
      assert(r.flip == 42 - delay);
      float a = flipTurn(r.tick - r.flipStart, r.flip);
      assert(a > last && a - last < .075f);
      pitch[r.tick] = last = a;
    }
    if (!launch && r.height)
      launch = r.tick;
    if (launch && !r.height)
      break;
  }
  assert(launch && r.tick - launch == 41 && !r.flip && last > .96f);
  assert(r.cleared == 1);
  if (r.flips) {
    assert(!r.sideways && r.spot == 1 && r.flipNotice > 0);
    GhostLap lap = {0};
    // Pad the remainder of the lap, then compare every airborne tick.
    int samples = length(course) / STEP_M;
    while (log.count < samples) {
      log.sample[log.count++] = 10 | (34u << 7);
      log.last += 10;
    }
    Ride finish = r;
    finish.flow = 0;
    finish.phase = FIRST;
    finish.tick = log.last;
    RecordBook book = {0};
    assert(storeRace(&book, &log, &finish));
    assert(readLap(&lap, &book, course));
    for (int t = launch; t <= r.tick; ++t)
      assert(fabsf(ghostAt(&lap, t).flip - pitch[t]) < .0001f);
    // Earlier saves have no extension. Their marks and spins survive.
    RecordBook old = {0};
    memcpy(&old, &book, offsetof(RecordBook, flips));
    assert(readLap(&lap, &old, course));
    assert(!ghostAt(&lap, launch + 26).flip);
  }
  return r;
}
static void checkFlips(void) {
  for (int k = 0; k < ROUTES; ++k) {
    for (int delay = 1; delay <= 21; ++delay) {
      int release = delay + (42 - delay) * 3 / 5;
      Ride r = trickTrial(k, delay, release, true, true);
      assert(r.flips == 1 && r.pumped);
      Ride early = trickTrial(k, delay, delay + 2, false, false);
      assert(!early.flips && early.spot == -1 && early.sideways && early.speed < r.speed);
      Ride late = trickTrial(k, delay, 55, false, false);
      assert(!late.flips && late.spot == -2 && late.sideways && late.speed < r.speed);
    }
  }
}

// Chain all fourteen flips into a first-place race. Each character
// encodes steering as well as the button edge or held direction.
static void flipLine(bool output) {
  Ride r;
  reset(&r, CROWNLINE, true);
  int air = 0;
  float angles[5000] = {0};
  while (r.phase == RACING && r.tick < 4999) {
    float distance = r.marker * 45 - r.s;
    int steer = sprintSteer(&r);
    bool launch = gap(r.route, r.marker) && distance < 6 && !r.height;
    r.pulling = air >= 5 && air < 26;
    if (air == 26)
      pump(&r);
    int row = launch ? 1 : air == 5 ? 2 : r.pulling ? 3 : air == 26 ? 4 : 0;
    if (output)
      putchar("L.Rl_r678abc123"[steer + 1 + 3 * row]);
    advance(&r, steer, true, false, launch || air == 5);
    assert(!r.sideways);
    savePoint(&r);
    angles[r.tick] = flipTurn(r.tick - r.flipStart, r.flip);
    air = r.height ? air + 1 : 0;
  }
  assert(r.phase == FIRST && r.gates == 31 && r.cleared == 14 && r.flips == 14);
  if (output)
    putchar(10);
  RecordBook book = {0};
  GhostLap lap = {0};
  checkGhost(r, &book);
  assert(readLap(&lap, &book, r.route));
  for (int t = 1; t <= r.tick; ++t)
    assert(fabsf(ghostAt(&lap, t).flip - angles[t]) < .0001f);
}
