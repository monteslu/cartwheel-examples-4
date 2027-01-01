// Each tuft has two long blades (nine vertices each) and four short
// blades. Only move tips and knees. Roots stay fixed on the terrain.
typedef struct {
  int first;
  float s, x, h, phase;
  P normal, down, last;
  bool flower;
} GrassStem;
enum { TUFTS = 2020 };
static GrassStem stems[PATCHES][TUFTS];
static int stemCount[PATCHES];
static bool flexed[PATCHES];

// Recover the tyre position as the bike crossed this particular stem.
// History comes from the fixed simulation so dropped draw frames cannot
// punch holes through a sweep of flattened grass.
static float tyreLoad(int rider, float at, float x) {
  float now = rider ? g.s : g.rival;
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
static void windGrass(void) {
  int tick = g.tick + g.fallTicks + titleTicks;
  float time = tick / 60.f;
  for (int slot = 0; slot < PATCHES; ++slot) {
    if (!stemCount[slot])
      continue;
    float ahead = (patchId[slot] + .5f) * METRES - g.s;
    float dist = fabsf(ahead);
    // Don't stream vertex buffers for strips behind the camera. Stagger
    // distant wind samples while retaining full rate at tyre contact.
    if (cameraMode == HELMET && ahead < -1.5f)
      continue;
    if (dist > 10 && !flexed[slot])
      continue;
    if (dist > 3 && dist <= 10 && (tick + slot) % 3)
      continue;
    flexed[slot] = dist <= 10;
    t3_attribute *a = detail[slot]->geometry->attributes[T3_ATTR_POSITION];
    P *v = a->array;
    for (int i = 0; i < stemCount[slot]; i++) {
      GrassStem *b = &stems[slot][i];
      float reach = turnProgress((8.5f - fabsf(g.s - b->s)) * .25f);
      if (!reach && !dot(b->last, b->last))
        continue;
      float gust =
          .16f * sinf(b->phase - time * 3.3f) + .081f * sinf(b->phase * 2.33f + time * 5.31f + b->x) + .095f;
      float pressed = tyreLoad(1, b->s, b->x);
      if (!g.freeride)
        pressed = fmaxf(pressed, tyreLoad(0, b->s, b->x));
      P push = add(mul(b->down, .78f * pressed), mul(b->normal, -.86f * pressed - .47f * gust * gust));
      P shift = mul(add(push, PT(gust, 0, .21f * gust)), reach * b->h);
      P delta = t3_vec3_sub(shift, b->last);
      b->last = shift;
      P mid = mul(delta, .42f);
      P *p = v + b->first;
      for (int j = 0; j < 2; j++, p += 9) {
        p[2] = add(p[2], mid);
        p[3] = p[2];
        p[7] = p[2];
        p[5] = add(p[5], mid);
        p[6] = p[5];
        p[8] = add(p[8], delta);
      }
      for (int j = 2; j < 12; j += 3)
        p[j] = add(p[j], delta);
      if (b->flower)
        for (int j = 12; j < 33; ++j)
          p[j] = add(p[j], delta);
    }
    a->version++;
  }
}
