// Reuse each three-metre strip for placement and a ground contact map.
// As in ridge(), the diagonal runs from the near right to the far left.
enum { STRIP_ROWS = 4 * METRES, CONTACT = 384 };
typedef struct {
  float x;
  P p;
} Anchor;
static Anchor bed[STRIP_ROWS + 1][COLS + 1];
static t3_mesh *contact[PATCHES];
static uint8_t contactMap[CONTACT][CONTACT][4];
static void beginStrip(int id) {
  memset(contactMap, 0, sizeof contactMap);
  for (int row = 0; row <= STRIP_ROWS; row++) {
    float s = id * METRES + row * .25f;
    for (int j = 0; j <= COLS; j++) {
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
  while (i < COLS - 1 && x > nearRow[i + 1].x * (1 - f) + farRow[i + 1].x * f)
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
  float u = (.5f + x / 7.f) * CONTACT;
  float v = s * CONTACT / METRES;
  float w = fmaxf(1.15f, radius * CONTACT / 7.f);
  float h = fmaxf(1.15f, radius * CONTACT / (METRES * foot.stride));
  for (int j = 0; j < 4; j++) {
    float t = j / 3.f;
    float strength = j == 0 ? .55f : .51f * beam * fminf(1, fmaxf(0, sun * 4)) * (1 - .54f * t);
    float px = u + t * dx * CONTACT / 7.f;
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
static int stamped[PATCHES];
static void tyrePrint(int id, int slot) {
  int end = (int)((g.rival - id * METRES) * CONTACT / METRES);
  if (end > CONTACT)
    end = CONTACT;
  if (end <= stamped[slot] || id < 0)
    return;
  t3_texture *map = contact[slot]->materials[0]->map;
  uint8_t *data = map->pixels;
  unsigned saved = seed;
  for (int y = stamped[slot]; y < end; y++) {
    float s = id * METRES + (y + .5f) * METRES / CONTACT;
    int sector = (int)(s / 45 + .5f);
    if (gap(route, sector) && fabsf(s - 45 * sector) < 5.5f)
      continue;
    float q = 4 * s;
    int k = (int)q;
    float x;
    if (s <= 6.75f)
      x = .45f * sinf(s * .21f);
    else {
      float next = k + 1 <= 4 * g.rival ? wheelLine[k + 1] : rivalLine(g.rival, g.s);
      x = wheelLine[k] + (next - wheelLine[k]) * (q - k);
    }
    float dirt = fminf(1, 12 * (margin(s, x < 0 ? -1 : 1) - fabsf(x)));
    if (dirt <= 0)
      continue;
    seed = 0xa319c8d7u ^ (unsigned)(id * CONTACT + y) * 0x9e3779b9u;
    float u = CONTACT * (.5f + x / 7.f);
    float soft = .56f + .23f * sinf(s * 2.2f) + .14f * cosf(6.7f * s) + .09f * sinf(17 * s);
    float roll = wheelDistance(s) * 12.7f;
    for (int i = (int)u - 4; i <= (int)u + 4; i++) {
      float offset = (i + .5f - u) * (7.f / CONTACT);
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
  stamped[slot] = end;
  map->version++;
}
static void finishStrip(int id, int slot) {
  if (!contact[slot]) {
    contact[slot] = newShadow(CONTACT, &contactMap[0][0][0]);
  }
  t3_mesh *mesh = contact[slot];
  t3_texture *map = mesh->materials[0]->map;
  stamped[slot] = 0;
  memcpy(map->pixels, contactMap, sizeof contactMap);
  map->version++;
  mesh->materials[0]->opacity = .92f;
  t3_geometry *geo = mesh->geometry;
  t3_attribute *pos = geo->attributes[T3_ATTR_POSITION], *texcoord = geo->attributes[T3_ATTR_UV];
  P *vertices = pos->array;
  t3_vec2 *coords = texcoord->array;
  int count = 0;
  for (int j = 0; j < STRIP_ROWS; j++) {
    if (voidAt(route, id * METRES + j * .25f + .125f))
      continue;
    for (int i = 0; i < COLS; i++)
      for (int k = 0; k < 6; k++) {
        int row = j + (k == 2 || k == 3 || k == 5);
        Anchor a = bed[row][i + (k == 1 || k == 4 || k == 5)];
        coords[count] = (t3_vec2){.5f + a.x / 7.f, (float)row / STRIP_ROWS};
        vertices[count++] = add(a.p, PT(0, .005f, 0));
      }
  }
  geo->draw_count = count;
  pos->version++;
  texcoord->version++;
  mesh->base.visible = count > 0;
}
