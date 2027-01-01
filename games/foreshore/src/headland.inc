// The cut bank and the water side both meet the same crown as the
// asphalt. Finer steps at the shoulder leave room for the gravel drain.
static float ease(float t) {
  t = fmaxf(0, fminf(1, t));
  return t * t * (3 - 2 * t);
}
static float rand2(int x, int y) {
  uint32_t w = (uint32_t)x * 0x82a92b9dU + (uint32_t)y * 0x19ee359dU;
  w = (w ^ (w >> 16)) * 0x7feb352dU;
  w = (w ^ (w >> 15)) * 0x846ca68bU;
  return (w ^ (w >> 16)) / 2147483648.f - 1;
}
static float terrain(float x, float y) {
  int i = (int)floorf(x), j = (int)floorf(y);
  float a = ease(x - i), b = ease(y - j);
  float m = rand2(i, j) * (1 - a) + rand2(i + 1, j) * a;
  float n = rand2(i, j + 1) * (1 - a) + rand2(i + 1, j + 1) * a;
  return m * (1 - b) + n * b;
}

static float height(float s, float x) {
  float d = fmaxf(0, fabsf(x) - 4.3f);
  float base = surfaceHeight(s, x);
  float drain = -.038f * ease(d / .286f);
  float broad = terrain(s * .018f + 11, x * .061f);
  float scar = terrain(.153f * s + d * .41f, x * .286f - s * .079f);
  float gravel = .059f * terrain(.71f * s + x * .281f, x * 1.16f) + .028f * terrain(s * 2.567f, x * 2.71f);
  float slope = ease((d - .176f) / 1.412f);
  float ridge = terrain(s * .042f + d * .11f, x * .38f);
  if (x < 0) {
    float shoulder = 1.328f + .78f * terrain(.056f * s, .5f);
    float bench = terrain(s * .011f, .89f);
    float ledge = ease((d - shoulder) / 3.754f);
    float walls = ledge * (4.4f + 4 * bench + 3.7f * broad + .78f * scar);
    float slump = terrain(d * .024f - s * .008f, s * .021f) * .36f;
    float high = (.617f + .286f * broad + slump + .087f * ridge) * (1 - .734f * ease((d - 23) / 128));
    return base + drain + gravel * ease(d / .32f) + slope * (.31f * scar + .81f * ridge + high * d) + walls;
  }
  // The last headland opens onto a level harbour. A cove and a rocky
  // spur break up the shoreline below the exposed sections.
  float cove = ease((s - 857) / 180);
  float spur = ease((s - 175) / 69) * ease((382 - s) / 55) + ease((s - 521) / 77) * ease((666 - s) / 61);
  float pitch = .085f + 2.21f * ease((d - 2) / 6) * (1 - .285f * cove - .71f * spur);
  float ridgeHeight = terrain(s * .0121f + 2, d * .048f) * (.82f + fminf(8, d * .39f));
  float fall = -d * (pitch + .211f * (1 + ridge)) - .28f * scar + ridgeHeight;
  float y = base + drain + gravel * ease(d / .318f) + slope * fall;
  return fmaxf(-138.f, y);
}

static const float profile[] = {0,     .146f,  .341f,  .589f, .856f, 1.133f, 1.459f, 1.907f,
                                2.28f, 2.673f, 3.10f,  3.68f, 4.39f, 5.16f,  6.01f,  6.87f,
                                7.91f, 9.2f,   10.61f, 12.7f, 15.2f, 19.4f,  24.3f,  29.6f,
                                36,    45,     58,     76,    103,   143,    181};
enum { ROWS = SECTION * 2, COLS = sizeof profile / sizeof *profile };
static P shelf[ROWS + 1][COLS];
static P sampleNormal(int i, int j) {
  P u = t3_vec3_sub(shelf[i][j < COLS - 1 ? j + 1 : j], shelf[i][j ? j - 1 : j]);
  P v = t3_vec3_sub(shelf[i < ROWS ? i + 1 : i][j], shelf[i ? i - 1 : i][j]);
  P N = unit(cross(u, v));
  return N.y < 0 ? mul(N, -1) : N;
}
static void shelfPoint(int i, int j) {
  P normal = sampleNormal(i, j);
  vertex(shelf[i][j], (Tint){normal.x, normal.y, normal.z}, profile[j], -shelf[i][j].z);
}
static void banks(int first, int side) {
  for (int i = 0; i <= ROWS; i++) {
    float s = first + i * .5f;
    for (int j = 0; j < COLS; j++) {
      float x = (4.3f + profile[j]) * side;
      P p = at(s, x, 0);
      float y = height(s, x);
      if (!j && (i & 1)) {
        p = mul(add(at(s - .5f, x, 0), at(s + .5f, x, 0)), .5f);
        y = p.y;
      }
      shelf[i][j] = PT(p.x, y, p.z);
    }
  }
  for (int i = 0; i < ROWS; i++)
    for (int j = 0; j < COLS - 1; j++) {
      if (shelf[i][j].y <= -138 && shelf[i + 1][j].y <= -138 && shelf[i][j + 1].y <= -138 &&
          shelf[i + 1][j + 1].y <= -138)
        continue;
      shelfPoint(i, j);
      shelfPoint(i, j + 1);
      shelfPoint(i + 1, j + 1);
      shelfPoint(i + 1, j + 1);
      shelfPoint(i + 1, j);
      shelfPoint(i, j);
    }
}
// Follow the actual triangle under each root, including the diagonal.
static P footing(float station, float distance) {
  float u = fminf(ROWS - .0001f, fmaxf(0, station * 2));
  int i = (int)u, j = 0;
  u -= i;
  while (j + 2 < COLS && profile[j + 1] < distance)
    j++;
  float v = (distance - profile[j]) / (profile[j + 1] - profile[j]);
  P a = shelf[i][j], c = shelf[i + 1][j + 1];
  if (u > v)
    return add(add(mul(a, 1 - u), mul(c, v)), mul(shelf[i + 1][j], u - v));
  return add(add(mul(a, 1 - v), mul(c, u)), mul(shelf[i][j + 1], v - u));
}
static void face(P a, P b, P c, P centre, float d) {
  P N = unit(cross(t3_vec3_sub(b, a), t3_vec3_sub(c, a)));
  if (dot(N, t3_vec3_sub(a, centre)) < 0)
    N = mul(N, -1);
  Tint m = {N.x, N.y, N.z};
  vertex(a, m, d, -a.z);
  vertex(b, m, d, -b.z);
  vertex(c, m, d, -c.z);
}
static void rock(P p, float size, float d) {
  int sides = 5 + (int)(rnd() * 4);
  float phi = 6.283f * rnd();
  float crush = (.37f + .44f * rnd()) * size;
  float rise = (.319f + .77f * rnd()) * size;
  float skew = rnd() - .5f;
  P bottom[8], top[8];
  P centre = add(p, PT(skew * size * .4f, rise * .24f, .21f * size * (rnd() - .5f)));
  P peak = add(centre, PT(.261f * size * (rnd() - .5f), rise * .82f, crush * (rnd() - .5f)));
  for (int i = 0; i < sides; i++) {
    float t = phi + 6.283185f * (i + .472f * rnd()) / sides;
    float x = (.73f + .412f * rnd()) * size;
    bottom[i] = add(p, PT(cosf(t) * x, -size * (.42f + .63f * rnd()), sinf(t) * crush));
    float r = .61f + .28f * rnd();
    top[i] = add(centre, PT(cosf(t) * x * r, rise * (.22f + .43f * rnd()), sinf(t) * crush * r));
  }
  for (int i = 0; i < sides; i++) {
    int j = (i + 1) % sides;
    face(bottom[i], bottom[j], top[i], centre, d);
    face(bottom[j], top[i], top[j], centre, d);
    face(top[i], top[j], peak, centre, d);
  }
}
static void crag(int first, int side) {
  material(GRASS);
  banks(first, side);
  int groups = side < 0 ? 11 : 5;
  for (int g = 0; g < groups; g++) {
    float t = rnd() * SECTION, d = .814f + 4.55f * rnd() * rnd();
    float size = (.113f + 1.165f * rnd()) * ease((d - .451f) / 1.95f);
    if (size < .026f)
      continue;
    int count = 3 + (int)(9 * rnd());
    for (int k = 0; k < count; k++) {
      float dist = fmaxf(.484f, d + (rnd() - .5f) * size * 2.52f);
      P p = footing(t + size * 3.1f * (rnd() - .5f), dist);
      float r = fminf(.83f * dist, size * (k ? .077f + .515f * rnd() : 1));
      if (r > .016f)
        rock(p, r, dist);
    }
  }
  for (int i = 0; i < 78; i++) {
    float s = SECTION * rnd(), d = .049f + .54f * rnd();
    float size = .009f + .043f * rnd() * rnd();
    rock(footing(s, d), size, d + .72f);
  }
  material(PINE);
  for (int i = 0; i < (side < 0 ? 37 : 19); i++) {
    float t = SECTION * rnd(), d = 1.732f + 28 * rnd() * rnd();
    if (side > 0)
      d += 6;
    P p = footing(t, d);
    float growth = terrain((first + t) * .036f, d * .113f) + .43f * terrain((first + t) * .084f, d * .39f);
    if (growth < -.23f || p.y < -126 || (side > 0 && p.y < grade(first + t) - 8))
      continue;
    float size = (4.6f + 11.7f * rnd()) * (.876f + .36f * growth);
    if (side > 0)
      size *= .71f;
    pine(add(p, PT(0, -.121f * size, 0)), size);
  }
}
