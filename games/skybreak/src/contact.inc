// Reuse each three-metre strip for placement and a ground contact map.
// As in ridge(), the diagonal runs from the near right to the far left.
enum { STRIP_ROWS = 4 * METRES, CONTACT = 384 };
typedef struct {
  float x;
  P p;
} Anchor;
static Anchor bed[STRIP_ROWS + 1][MAX_COLS + 1];
static t3_mesh *contact[PATCHES];
static uint8_t contactMap[CONTACT][CONTACT][4];
// Preserve the centre's texel density. Compress the extra strip on
// the left into the unused margin, keeping all UVs inside the texture.
static float contactScale(float x) {
  return openSlope ? .4f : route == CROWNLINE && x < -1.58f ? .32f : 1;
}
static float contactX(float x) {
  if (openSlope)
    return .4f * x; // 17.5 metres across, including both edges.
  return route == CROWNLINE && x < -1.58f ? -1.58f + .32f * (x + 1.58f) : x;
}
static void beginStrip(int id) {
  memset(contactMap, 0, sizeof contactMap);
  for (int row = 0; row <= STRIP_ROWS; row++) {
    float s = id * METRES + row * .25f;
    for (int j = 0; j <= contactCols(); j++) {
      float x = trailColumn(s, j);
      bed[row][j] = (Anchor){x, ground(s, x)};
    }
  }
}
typedef struct {
  P base, normal, across, uphill;
  float stride;
} Footing;
static Footing footing(float alongStrip, float x) {
  float f = fminf(STRIP_ROWS - .0001f, fmaxf(0, 4 * alongStrip));
  int j = (int)f;
  f -= j;
  Anchor *nearRow = bed[j], *farRow = bed[j + 1];
  int i = 0;
  while (i < contactCols() - 1 && x > nearRow[i + 1].x * (1 - f) + farRow[i + 1].x * f)
    i++;
  Anchor a = nearRow[i], b = nearRow[i + 1], c = farRow[i], d = farRow[i + 1];
  float delta = x - ((1 - f) * b.x + f * c.x);
  Anchor l = delta < 0 ? a : c, r = delta < 0 ? b : d;
  P tangent = t3_vec3_sub(r.p, l.p);
  float u = fmaxf(f - 1, fminf(f, delta / fmaxf(.001f, r.x - l.x)));
  P base = add(add(mul(b.p, 1 - f), mul(c.p, f)), mul(tangent, u));
  P across = unit(tangent);
  P down = t3_vec3_sub(c.p, b.p);
  P normal = unit(cross(across, down));
  P uphill = cross(across, normal);
  return (Footing){base, normal, across, uphill, fmaxf(1, -4 * dot(uphill, down))};
}
// Soft ambient contact plus a directional extension away from the sun.
// Keep a clear border for linear filtering where the strip wraps.
static void imprint(float s, float x, Footing foot, float radius, float height, float beam) {
  float sun = dot(foot.normal, day.direction);
  float reach = height / fmaxf(.32f, sun);
  float dx = -dot(day.direction, foot.across) * reach;
  float ds = dot(day.direction, foot.uphill) * reach;
  float u = (.5f + contactX(x) / 7.f) * CONTACT;
  float v = s * CONTACT / METRES;
  float scale = contactScale(x);
  float w = fmaxf(1.15f, scale * radius * CONTACT / 7.f);
  float h = fmaxf(1.15f, radius * CONTACT / (METRES * foot.stride));
  for (int j = 0; j < 4; j++) {
    float t = j / 3.f;
    float strength = j == 0 ? .55f : .51f * beam * fminf(1, fmaxf(0, sun * 4)) * (1 - .54f * t);
    float px = u + t * scale * dx * CONTACT / 7.f;
    float py = v + t * ds * CONTACT / (METRES * foot.stride);
    for (int y = (int)(py - h); y <= py + h; y++) {
      if (y < 1 || y >= CONTACT - 1)
        continue;
      float q = (y + .5f - py) / h;
      for (int k = (int)(px - w); k <= px + w; k++) {
        if (k < 1 || k >= CONTACT - 1)
          continue;
        float p = (k + .5f - px) / w;
        float a = (1 - p * p - q * q) * strength;
        uint8_t *pixel = contactMap[y][k];
        if (a * 255 > pixel[3])
          pixel[3] = (uint8_t)(255 * a);
      }
    }
  }
}
// Stamp only new rows of the rival's track into the contact texture. Mud
// takes a deeper impression than hardpack. Break the edges up with grit.
static int stamped[OPPONENTS][PATCHES], pressedThrough[PATCHES];
// Interpolate the actual tyre path between physics ticks. Replaying the
// history rebuilds just the visible portion after a rewind. Never bridge air.
static void rearPrint(int id, int slot) {
  if (id < 0 || g.tick < 2 || pressedThrough[slot] >= CONTACT)
    return;
  float base = id * METRES;
  if (base > g.s || base + METRES < g.s - 10)
    return;
  t3_texture *map = contact[slot]->materials[0]->map;
  uint8_t *data = map->pixels;
  int end = pressedThrough[slot];
  unsigned saved = seed;
  for (int age = TRAIL_TICKS - 2; age >= 0; --age) {
    int t = g.tick - age;
    if (t < 2)
      continue;
    ContactSample a = track[1][(t - 1) % TRAIL_TICKS], b = track[1][t % TRAIL_TICKS];
    if (!a.force || !b.force || b.s <= a.s || b.s < base || a.s >= base + METRES)
      continue;
    int y = (int)ceilf((a.s - base) * CONTACT / METRES - .5f);
    if (y < end)
      y = end;
    for (; y < CONTACT; ++y) {
      float s = base + (y + .5f) * METRES / CONTACT;
      if (s >= b.s)
        break;
      end = y + 1;
      float f = (s - a.s) / (b.s - a.s);
      float x = a.x + (b.x - a.x) * f;
      float slip = a.smear + (b.smear - a.smear) * f;
      float load = fminf(1.6f, a.force + (b.force - a.force) * f);
      float width = .044f + .085f * slip + .012f * load;
      width *= contactScale(x);
      float u = CONTACT * (.5f + contactX(x) / 7);
      seed = (unsigned)(id * CONTACT + y) * 0x75bcd15u ^ 0x984bd6u;
      float roll = wheelDistance(s) * 14.3f;
      for (int i = (int)u - 10; i <= (int)u + 10; ++i) {
        if (i < 0 || i >= CONTACT)
          continue;
        float dx = (i + .5f - u) * (7.f / CONTACT);
        float q = fabsf(dx) / width + .31f * (rnd() - .5f);
        if (q >= 1)
          continue;
        float lug = roll + .31f * q + (dx > 0 ? .5f : 0);
        float bite = (1 - slip) * (.5f + .45f * cosf(6.283f * lug)) + .86f * slip;
        float shade = (.26f + .32f * load) * (.46f + .54f * bite) * (.64f + .43f * rnd()) * (1 - q * q);
        uint8_t *alpha = &data[4 * (y * CONTACT + i) + 3];
        *alpha += (uint8_t)((255 - *alpha) * shade);
      }
    }
  }
  seed = saved;
  if (end != pressedThrough[slot]) {
    pressedThrough[slot] = end;
    map->version++;
  }
}
static void treadPrint(int id, int slot, int rider) {
  float pos = station(rider);
  int end = (int)((pos - id * METRES) * CONTACT / METRES);
  if (end > CONTACT)
    end = CONTACT;
  if (end <= stamped[rider][slot] || id < 0)
    return;
  t3_texture *map = contact[slot]->materials[0]->map;
  uint8_t *data = map->pixels;
  unsigned saved = seed;
  for (int y = stamped[rider][slot]; y < end; y++) {
    float s = id * METRES + (y + .5f) * METRES / CONTACT;
    if (!uncut && fabsf(rivalAir(route, s)) < 1)
      continue;
    float q = 4 * s;
    int k = (int)q;
    float x;
    if (!g.cup && !g.four.active && s <= 6.75f)
      x = .45f * sinf(s * .21f);
    else {
      float next = k + 1 <= 4 * pos ? wheelLine[rider][k + 1] : lateralLine(rider);
      x = wheelLine[rider][k] + (next - wheelLine[rider][k]) * (q - k);
    }
    float dirt = fminf(1, 12 * (margin(s, x < 0 ? -1 : 1) - fabsf(x)));
    if (openSlope && ridgeMeadow(s) > 0)
      dirt = .38f + .62f * turnProgress(.91f - 5 * meadowGap(meadowTrail(s), x));
    else if (openSlope && x < 0 && wornLine(s) < -.2f)
      dirt = fmaxf(dirt, fminf(1, 12 * (branchWidth(s) - fabsf(x - wornLine(s)))));
    if (g.cup && route == CROWNLINE && x < -1.35f && outsideLine(route, s) < -.2f)
      dirt = fmaxf(dirt, fminf(1, 12 * (branchWidth(s) - fabsf(x - outsideLine(route, s)))));
    if (dirt <= 0)
      continue;
    seed = 0xa319c8d7u ^ (unsigned)(id * CONTACT + y) * 0x9e3779b9u;
    float u = CONTACT * (.5f + contactX(x) / 7.f);
    float soft = .56f + .23f * sinf(s * 2.2f) + .14f * cosf(6.7f * s) + .09f * sinf(17 * s);
    float roll = wheelDistance(s) * 12.7f;
    for (int i = (int)u - 4; i <= (int)u + 4; i++) {
      if (i < 1 || i >= CONTACT - 1)
        continue;
      float offset = (i + .5f - u) * (7.f / CONTACT) / (openSlope ? .4f : 1);
      float edge = fabsf(offset) + .015f * (rnd() - .5f);
      float lug = roll + edge * 6 + (offset < 0 ? .42f : 0);
      float tooth = fabsf(lug - floorf(lug) - .5f) < .22f ? .53f : 0;
      float shade = soft * dirt * fmaxf(0, 1 - edge * 16) * (.55f + tooth + .38f * rnd());
      uint8_t *a = data + 4 * (y * CONTACT + i) + 3;
      if (shade * 255 > *a)
        *a = (uint8_t)(255 * fminf(1, shade));
    }
  }
  seed = saved;
  stamped[rider][slot] = end;
  map->version++;
}
static bool tracksCurrent(int id, int slot) {
  for (int i = 0; i < OPPONENTS; i++)
    if (stamped[i][slot] &&
        (!showRival() || i >= racers() || stamped[i][slot] > (station(i) - id * METRES) * CONTACT / METRES))
      return false;
  return true;
}
static void tyrePrint(int id, int slot) {
  rearPrint(id, slot);
  if (showRival())
    for (int i = 0; i < racers(); i++)
      treadPrint(id, slot, i);
}
static void finishStrip(int id, int slot) {
  if (!contact[slot]) {
    contact[slot] = newShadow(CONTACT, &contactMap[0][0][0]);
  }
  t3_mesh *mesh = contact[slot];
  t3_texture *map = mesh->materials[0]->map;
  pressedThrough[slot] = 0;
  for (int i = 0; i < OPPONENTS; i++)
    stamped[i][slot] = 0;
  memcpy(map->pixels, contactMap, sizeof contactMap);
  map->version++;
  mesh->materials[0]->opacity = .92f;
  t3_geometry *geo = mesh->geometry;
  t3_attribute *pos = geo->attributes[T3_ATTR_POSITION], *texcoord = geo->attributes[T3_ATTR_UV];
  P *vertices = pos->array;
  t3_vec2 *coords = texcoord->array;
  int count = 0;
  for (int j = 0; j < STRIP_ROWS; j++) {
    if (washout(id * METRES + j * .25f + .125f))
      continue;
    for (int i = 0; i < contactCols(); i++)
      for (int k = 0; k < 6; k++) {
        int row = j + (k == 2 || k == 3 || k == 5);
        Anchor a = bed[row][i + (k == 1 || k == 4 || k == 5)];
        coords[count] = (t3_vec2){.5f + contactX(a.x) / 7.f, (float)row / STRIP_ROWS};
        vertices[count++] = add(a.p, PT(0, .005f, 0));
      }
  }
  geo->draw_count = count;
  pos->version++;
  texcoord->version++;
  mesh->base.visible = count > 0;
}
