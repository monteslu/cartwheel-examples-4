// Each tuft carries its own count of arching ribbons and narrow
// single-triangle leaves. Roots stay seated while the wheels press
// down the outer half of a blade and any panicle attached to it.
typedef struct {
  int first;
  float s, x, h;
  P normal, down, last;
  bool flower;
  uint8_t longLeaves, shoots;
} GrassStem;
enum { TUFTS = 2540 };
static GrassStem stems[PATCHES + 1][TUFTS];
static int stemCount[PATCHES + 1];
static bool flexed[PATCHES];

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
static float tyreLoad(int rider, float at, float x) {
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
      float pressed = tyreLoad(1, b->s, b->x);
      if (!g.freeride)
        for (int j = 0; j < racers(); j++)
          pressed = fmaxf(pressed, tyreLoad(model(j), b->s, b->x));
      if (!pressed && !dot(b->last, b->last))
        continue;
      if (pressed)
        flexed[slot] = true;
      P shift = mul(add(mul(b->down, .78f), mul(b->normal, -.86f)), pressed * b->h);
      P delta = t3_vec3_sub(shift, b->last);
      if (b->first < first)
        first = b->first;
      int end = 3 * b->shoots;
      past = b->first + 9 * b->longLeaves + end + (b->flower ? 21 : 0);
      b->last = shift;
      P mid = mul(delta, .42f);
      P *p = v + b->first;
      for (int j = 0; j < b->longLeaves; j++, p += 9) {
        p[2] = add(p[2], mid);
        p[3] = p[2];
        p[7] = p[2];
        p[5] = add(p[5], mid);
        p[6] = p[5];
        p[8] = add(p[8], delta);
      }
      for (int j = 2; j < end; j += 3)
        p[j] = add(p[j], delta);
      if (b->flower)
        for (int j = end; j < end + 21; ++j)
          p[j] = add(p[j], delta);
    }
    if (past > first) {
      t3_attribute_add_update_range(a, first, past - first);
      a->version++;
    }
  }
}
