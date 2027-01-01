// Traffic shares the surveyed profiles with the five road bridges.
// Sample by distance, not segment number. Rewinding a run restores the
// position of every bus and car without any additional replay data.
enum { PER_LANE = 48, MOTORISTS = CROSSINGS * 2 * PER_LANE, PER_CAR = 66 };
typedef struct {
  int route;
  float start, speed, offset;
} Motorist;
static Motorist vehicles[MOTORISTS];
static float chainage[CROSSINGS][20];
static P chassis[MOTORISTS][PER_CAR];
static t3_mesh *convoy;

static P arterial(int road, float s) {
  const Avenue *route = &avenues[road];
  const float *mile = chainage[road];
  int end = turns(route);
  int j = 0;
  while (j + 1 < end && s > mile[j + 1])
    j++;
  float t = (s - mile[j]) / (mile[j + 1] - mile[j]);
  P a = junction(route, j), b = junction(route, j + 1);
  P p = add(a, mul(t3_vec3_sub(b, a), t));
  if (j == route->deck) {
    // The roadway is made from 32 chords. Use their actual chord
    // heights, including the shorter end segments at each abutment.
    int i = (int)fminf(31, 32 * t);
    float h = deckLevel(route->style, i / 32.f), next = deckLevel(route->style, (i + 1) / 32.f);
    p.y += h + (next - h) * (32 * t - i);
  }
  return p;
}
static void motorTraffic(void) {
  t3_attribute *pos = convoy->geometry->attributes[T3_ATTR_POSITION];
  P *points = (P *)pos->array;
  for (int i = 0; i < MOTORISTS; ++i) {
    const Motorist *m = &vehicles[i];
    const Avenue *street = &avenues[m->route];
    float length = chainage[m->route][turns(street)];
    float dist = m->start + g.tick * (m->speed / 60.f);
    float s = dist - floorf(dist / length) * length;
    P p = arterial(m->route, s);
    P forward = unit(t3_vec3_sub(arterial(m->route, s + 4), arterial(m->route, s - 4)));
    if (m->speed < 0)
      forward = mul(forward, -1);
    P right = unit(PT(-forward.z, 0, forward.x));
    p = add(p, mul(right, m->offset));
    float size = turnProgress(fminf(s, length - s) / 51.f);
    for (int k = 0; k < PER_CAR; ++k) {
      P q = chassis[i][k];
      P d = add(mul(right, q.x), mul(forward, q.z));
      d.y += q.y;
      *points++ = add(p, mul(d, size));
    }
  }
  pos->version++;
}
static void startTraffic(void) {
  static const unsigned paint[] = {0xb34a2c, 0xfaf1df, 0x342e33, 0x729ba6, 0x405062, 0xe0dcd4,
                                   0x928f8d, 0x637061, 0xddbb6d, 0x929ca5, 0x3a2c24, 0xfff9f2};
  _Static_assert(MOTORISTS * PER_CAR < MAXV, "Road traffic must fit one draw");
  material(METRO);
  seed = 0xaba42f31u;
  int ncar = 0;
  for (int road = 0; road < CROSSINGS; ++road) {
    const Avenue *route = &avenues[road];
    float *mile = chainage[road];
    int end = turns(route);
    for (int j = 0; j < end; ++j) {
      P diff = t3_vec3_sub(junction(route, j + 1), junction(route, j));
      mile[j + 1] = mile[j] + sqrtf(dot(diff, diff));
    }
    // Keep each lane at a common pace with varied following distances.
    for (int side = -1; side <= 1; side += 2) {
      float speed = side * (9 + 5.6f * rnd());
      for (int k = 0; k < PER_LANE; ++k) {
        float shift = (k + .19f + .62f * rnd()) * (mile[end] / PER_LANE);
        float lane = route->style == 2 ? 4.7f : 2.72f;
        vehicles[ncar++] = (Motorist){road, shift, speed, lane};
        bool bus = rnd() < .104f, truck = !bus && rnd() < .133f;
        float l = bus ? 6.43f : truck ? 4.8f : 1.99f + .87f * rnd();
        float w = bus || truck ? 1.41f : .91f + .23f * rnd();
        float h = bus ? 3.61f : truck ? 3.94f : 1.35f + .67f * rnd();
        Tint colour = t3_color_hex(bus ? (road % 2 ? 0xeca334 : 0xa62b22) : paint[(int)(rnd() * 12) % 12]);
        float x = w + .46f, z = l + .78f;
        deckFace(PT(-x, .09f, -z), PT(x, .09f, -z), PT(x, .09f, z), PT(-x, .09f, z), t3_color_hex(0x15191f));
        deckhouse(w, -l, l, .18f, h * .58f, colour, colour);
        Tint glass = t3_color_hex(0x1b3140);
        deckhouse(w * .95f, -l * (truck || bus ? .99f : .75f),
                  l * (bus     ? .99f
                       : truck ? .58f
                               : .52f),
                  .18f + h * .58f, h * .42f, truck ? t3_color_hex(0xb5ae9f) : glass,
                  truck || bus ? t3_color_hex(0xe3dac9) : colour);
      }
    }
  }
  if (n != PER_CAR * MOTORISTS)
    CW_FATAL("Bad traffic geometry");
  memcpy(chassis, xyz, sizeof chassis);
  convoy = (t3_mesh *)flush();
  convoy->base.frustum_culled = false;
  convoy->geometry->attributes[T3_ATTR_POSITION]->usage = T3_DYNAMIC_DRAW;
  motorTraffic();
}
