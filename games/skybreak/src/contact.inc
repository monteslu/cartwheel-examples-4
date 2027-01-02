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
static void finishStrip(int id, int slot) {
  if (!contact[slot]) {
    contact[slot] = newShadow(CONTACT, &contactMap[0][0][0]);
  }
  t3_mesh *mesh = contact[slot];
  t3_texture *map = mesh->materials[0]->map;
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
