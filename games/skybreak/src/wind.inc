enum { TUFTS = 2540, OPEN_TUFTS = 4112 };
static GrassStem stems[PATCHES + 1][OPEN_TUFTS];
static int stemCount[PATCHES + 1];
static bool flexed[PATCHES];
static P restMeadow[PATCHES][MAXV];

// Reject whole swaths of grass with one interval per wheel. Include the
// airborne samples too, since the end of a segment can be a landing.
typedef struct {
  float lo, hi;
} TrackWidth;
static TrackWidth swept[FIELD];
static void traceWidth(int rider) {
  float lo = 1e5f, hi = -1e5f;
  for (int age = 0; age < g.tick && age < TRAIL_TICKS; ++age) {
    float x = track[rider][(g.tick - age) % TRAIL_TICKS].x;
    if (x < lo)
      lo = x;
    if (x > hi)
      hi = x;
  }
  swept[rider] = (TrackWidth){lo - .281f, hi + .281f};
}
// Recover the tyre position as the bike crossed this particular stem.
// History comes from the fixed simulation so dropped draw frames cannot
// punch holes through a sweep of flattened grass.
static float tyreLoad(int rider, const GrassStem *stem) {
  float at = stem->s, x = stem->x;
  if (x < swept[rider].lo || x > swept[rider].hi)
    return 0;
  float now = rider == 1 ? g.s : station(rider ? rider - 1 : 0);
  if (at > now + .33f || at < now - 11 || !g.tick)
    return 0;
  int age = 0;
  ContactSample wheel = track[rider][g.tick % TRAIL_TICKS];
  while (wheel.s > at && age + 1 < TRAIL_TICKS && age + 1 < g.tick) {
    ContactSample prev = track[rider][(g.tick - age - 1) % TRAIL_TICKS];
    if (prev.s <= at) {
      float t = (at - prev.s) / fmaxf(.001f, wheel.s - prev.s);
      wheel.x = prev.x + t * (wheel.x - prev.x);
      if (stem->blossom && prev.s < at && wheel.force)
        clipFlower(&clipped[rider][age], stem, fabsf(x - wheel.x), wheel.force);
      break;
    }
    age++;
    wheel = prev;
  }
  if (!wheel.force || wheel.s > at + .65f)
    return 0;
  float contact = turnProgress(1 - fabsf(x - wheel.x) / .28f);
  return contact * turnProgress((now + .33f - at) / .38f) * turnProgress(1 - age / (float)TRAIL_TICKS);
}
static void flattenGrass(void) {
  memset(clipped, 0, sizeof clipped);
  traceWidth(1);
  if (!g.freeride)
    for (int i = 0; i < racers(); i++)
      traceWidth(model(i));
  for (int slot = 0; slot < PATCHES; ++slot) {
    if (!stemCount[slot])
      continue;
    float start = patchId[slot] * METRES;
    bool near = start < g.s + .33f && start + METRES > g.s - 11;
    if (!g.freeride)
      for (int j = 0; j < racers(); j++)
        near |= start < station(j) + .33f && start + METRES > station(j) - 11;
    if (!near && !flexed[slot])
      continue;
    int first = MAXV, past = 0;
    flexed[slot] = false;
    t3_attribute *a = detail[slot]->geometry->attributes[T3_ATTR_POSITION];
    P *v = a->array;
    for (int i = 0; i < stemCount[slot]; i++) {
      GrassStem *b = &stems[slot][i];
      float pressed = tyreLoad(1, b);
      if (!g.freeride)
        for (int j = 0; j < racers(); j++)
          pressed = fmaxf(pressed, tyreLoad(model(j), b));
      if (pressed)
        flexed[slot] = true;
      if (pressed == b->pressure)
        continue;
      if (b->first < first)
        first = b->first;
      past = bendTuft(b, v, restMeadow[slot], pressed);
    }
    if (past > first) {
      t3_attribute_add_update_range(a, first, past - first);
      a->version++;
    }
  }
}
