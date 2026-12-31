// Rasterise the two moving silhouettes in a plane normal to sunlight.
// A shared scratch mask avoids double-darkening overlapping triangles.
enum { RES = 192, ROWS = 24, COLS = 18, SHADOW_VERTS = ROWS * COLS * 6 };
static uint8_t mask[RES][RES], pixels[RES][RES][4];
static P shadowX, shadowY;
static t3_mesh *newShadow(int resolution, const uint8_t *data) {
  material(PUFF);
  opacity = .6f;
  memset(xyz, 0, SHADOW_VERTS * sizeof(*xyz));
  memset(uv, 0, SHADOW_VERTS * sizeof(*uv));
  for (int i = 0; i < SHADOW_VERTS; ++i)
    rgb[i] = (Tint){.014f, .026f, .055f};
  n = SHADOW_VERTS;
  t3_mesh *mesh = (t3_mesh *)flush();
  mesh->base.frustum_culled = false;
  t3_texture *map = t3_data_texture_new(resolution, resolution, data);
  map->min_filter = map->mag_filter = T3_LINEAR;
  map->wrap_s = map->wrap_t = T3_REPEAT;
  t3_material_set_map(mesh->materials[0], map);
  t3_release(map);
  mesh->geometry->attributes[T3_ATTR_POSITION]->usage = T3_DYNAMIC_DRAW;
  mesh->geometry->attributes[T3_ATTR_UV]->usage = T3_DYNAMIC_DRAW;
  opacity = 1;
  return mesh;
}
static void beginShadow(void) {
  memset(mask, 0, sizeof mask);
  shadowX = unit(cross(day.direction, PT(0, 0, 1)));
  shadowY = cross(day.direction, shadowX);
}
static t3_vec2 shadowUV(P p) { return (t3_vec2){.5f + dot(p, shadowX) * .22f, .5f + dot(p, shadowY) * .22f}; }
static void castPart(t3_attribute *index) {
  const uint32_t *idx = index->array;
  for (int i = 0; i < index->count; i += 3) {
    t3_vec2 a = uv[idx[i]], b = uv[idx[i + 1]], c = uv[idx[i + 2]];
    float ax = a.x * RES, ay = a.y * RES;
    float bx = b.x * RES, by = b.y * RES;
    float cx = c.x * RES, cy = c.y * RES;
    // Most spoke and chain triangles cover no sample centre. Reject them
    // before the edge tests and keep two clear texels for the filter.
    float xmin = ax < bx ? ax : bx, xmax = ax > bx ? ax : bx;
    int x0 = (int)((xmin < cx ? xmin : cx) + .5f);
    int x1 = (int)((xmax > cx ? xmax : cx) - .5f);
    if (x0 > x1)
      continue;
    float ymin = ay < by ? ay : by, ymax = ay > by ? ay : by;
    int y0 = (int)((ymin < cy ? ymin : cy) + .5f);
    int y1 = (int)((ymax > cy ? ymax : cy) - .5f);
    if (x0 < 2)
      x0 = 2;
    if (x1 > RES - 3)
      x1 = RES - 3;
    if (y0 < 2)
      y0 = 2;
    if (y1 > RES - 3)
      y1 = RES - 3;
    for (int y = y0; y <= y1; y++)
      for (int x = x0; x <= x1; x++) {
        if (mask[y][x])
          continue;
        float u = (bx - ax) * (y + .5f - ay) - (by - ay) * (x + .5f - ax);
        float v = (cx - bx) * (y + .5f - by) - (cy - by) * (x + .5f - bx);
        float w = (ax - cx) * (y + .5f - cy) - (ay - cy) * (x + .5f - cx);
        if ((u >= 0 && v >= 0 && w >= 0) || (u <= 0 && v <= 0 && w <= 0))
          mask[y][x] = 255;
      }
  }
}
static float trailColumn(float t, int i) {
  int k = i - COLS / 2;
  int side = k < 0 ? -1 : 1;
  float width = margin(t, side);
  float x = abs(k) <= 4 ? k * width * .25f : side * (width + (edge(route, t) - width) * (abs(k) - 4) * .2f);
  return x;
}
static void projectShadow(t3_mesh *mesh, P origin, float s);
static void receiveShadow(t3_mesh *mesh, P origin, float s, float transmission) {
  t3_material *mat = mesh->materials[0];
  t3_texture *map = mat->map;
  for (int y = 1; y < RES - 1; y++)
    for (int x = 1; x < RES - 1; x++) {
      int sum = mask[y][x] * 4 + mask[y - 1][x] + mask[y + 1][x] + mask[y][x - 1] + mask[y][x + 1];
      pixels[y][x][0] = pixels[y][x][1] = pixels[y][x][2] = 255;
      pixels[y][x][3] = sum / 8;
    }
  memcpy(map->pixels, pixels, sizeof pixels);
  map->version++;
  mat->opacity = .65f * transmission;
  projectShadow(mesh, origin, s);
}
static void projectShadow(t3_mesh *mesh, P origin, float s) {
  // Match the terrain's exact triangles so the contact patch follows
  // ruts and banking and never bridges the open air between ledges.
  t3_geometry *geo = mesh->geometry;
  t3_attribute *pos = geo->attributes[T3_ATTR_POSITION], *coords = geo->attributes[T3_ATTR_UV];
  P *p = pos->array;
  t3_vec2 *st = coords->array;
  int count = 0;
  P row[2][COLS + 1];
  for (int j = 0; j <= ROWS; j++) {
    float t = .25f * (floorf(s * 4) + j - ROWS / 2);
    P *now = row[j % 2], *prev = row[1 - j % 2];
    for (int i = 0; i <= COLS; i++) {
      float x = trailColumn(t, i);
      now[i] = ground(t, x);
      now[i].y += .009f;
    }
    if (!j || voidAt(route, t - .125f))
      continue;
    for (int i = 0; i < COLS; i++) {
      P quad[] = {prev[i], prev[i + 1], now[i], now[i], prev[i + 1], now[i + 1]};
      for (int k = 0; k < 6; k++) {
        t3_vec2 q = shadowUV(t3_vec3_sub(quad[k], origin));
        st[count] = (t3_vec2){fminf(.999f, fmaxf(.001f, q.x)), fminf(.999f, fmaxf(.001f, q.y))};
        p[count++] = quad[k];
      }
    }
  }
  geo->draw_count = count;
  pos->version++;
  coords->version++;
  mesh->base.visible = count > 0;
}

// Soft occlusion from the frame and two narrow tyre contacts survives in
// cloud shadow, where the directional silhouette disappears entirely.
enum { AO_SIZE = 96 };
static t3_mesh *ambientShadow(void) {
  static uint8_t clear[AO_SIZE][AO_SIZE][4];
  return newShadow(AO_SIZE, &clear[0][0][0]);
}
static void tyreShadow(t3_mesh *mesh, P origin, float s, float air, float lift, float slide) {
  if (air > .4f)
    return;
  P sunX = shadowX, sunY = shadowY;
  float heading = bearing(s) + .08f * slide;
  float slope = incline(s);
  shadowX = lateral(heading, 2.9f);
  shadowY = add(along(heading, 1.6f * cosf(slope)), PT(0, -1.6f * sinf(slope), 0));
  t3_material *m = mesh->materials[0];
  m->opacity = .81f * (1 - air / .4f);
  uint8_t *pixel = m->map->pixels;
  float tyre[AO_SIZE], frame[AO_SIZE];
  for (int i = 0; i < AO_SIZE; ++i) {
    float x = ((i + .5f) / AO_SIZE - .5f) / (.22f * 2.9f);
    tyre[i] = expf(-179 * x * x);
    frame[i] = expf(-13 * x * x);
  }
  for (int j = 0; j < AO_SIZE; ++j) {
    float z = ((j + .5f) / AO_SIZE - .5f) / (.22f * 1.6f);
    float rear = z + .433f, front = z - .799f;
    float contact =
        .83f * expf(-35 * rear * rear) + .78f * fmaxf(0, 1 - 6 * lift) * expf(-35 * front * front);
    float diffuse = .49f * expf(-2.1f * (z + lift * .28f) * (z + lift * .28f));
    diffuse *= fminf(1, .125f * fminf(j, AO_SIZE - 1 - j));
    for (int i = 0; i < AO_SIZE; ++i, pixel += 4) {
      pixel[0] = pixel[1] = pixel[2] = 255;
      pixel[3] = 255 * fminf(1, contact * tyre[i] + diffuse * frame[i]);
    }
  }
  m->map->version++;
  projectShadow(mesh, origin, s);
  shadowX = sunX;
  shadowY = sunY;
}
