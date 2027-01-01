// Project each rider's light-space render target onto the same grid
// as the tread. Ambient tyre contact uses a smaller analytical mask.
enum { RES = 384, ROWS = 24, MAX_COLS = 26, SHADOW_VERTS = ROWS * MAX_COLS * 6 };
static int contactCols(void) { return 8 + cuts(-1) + cuts(1); }
static int contactCentre(void) { return 4 + cuts(-1); }
static P shadowX, shadowY;
static t3_mesh *projectionMesh(t3_texture *map) {
  material(PUFF);
  opacity = .6f;
  memset(xyz, 0, SHADOW_VERTS * sizeof(*xyz));
  memset(uv, 0, SHADOW_VERTS * sizeof(*uv));
  for (int i = 0; i < SHADOW_VERTS; ++i)
    rgb[i] = (Tint){.014f, .026f, .055f};
  n = SHADOW_VERTS;
  t3_mesh *mesh = (t3_mesh *)flush();
  mesh->base.frustum_culled = false;

  map->min_filter = map->mag_filter = T3_LINEAR;
  map->wrap_s = map->wrap_t = T3_REPEAT;
  t3_material_set_map(mesh->materials[0], map);
  t3_release(map);
  mesh->geometry->attributes[T3_ATTR_POSITION]->usage = T3_DYNAMIC_DRAW;
  mesh->geometry->attributes[T3_ATTR_UV]->usage = T3_DYNAMIC_DRAW;
  opacity = 1;
  return mesh;
}
static t3_mesh *newShadow(int width, const uint8_t *bytes) {
  return projectionMesh(t3_data_texture_new(width, width, bytes));
}
static t3_vec2 shadowUV(P p) { return (t3_vec2){.5f + dot(p, shadowX) * .22f, .5f + dot(p, shadowY) * .22f}; }
static float trailColumn(float t, int i) {
  int k = i - contactCentre();
  int side = k < 0 ? -1 : 1;
  float width = margin(t, side);
  float x = abs(k) <= 4 ? k * width * .25f : shoulderX(t, side, abs(k) - 4, width);
  return x;
}
static void projectShadow(t3_mesh *mesh, P origin, float s) {
  // Match the terrain's exact triangles so the contact patch follows
  // ruts and banking and never bridges the open air between ledges.
  t3_geometry *geo = mesh->geometry;
  t3_attribute *pos = geo->attributes[T3_ATTR_POSITION], *coords = geo->attributes[T3_ATTR_UV];
  P *p = pos->array;
  t3_vec2 *st = coords->array;
  int count = 0;
  P row[2][MAX_COLS + 1];
  for (int j = 0; j <= ROWS; j++) {
    float t = .25f * (floorf(s * 4) + j - ROWS / 2);
    P *now = row[j % 2], *prev = row[1 - j % 2];
    for (int i = 0; i <= contactCols(); i++) {
      float x = trailColumn(t, i);
      now[i] = ground(t, x);
      now[i].y += .009f;
    }
    if (!j || voidAt(route, t - .125f))
      continue;
    for (int i = 0; i < contactCols(); i++) {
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
  return projectionMesh(t3_data_texture_new(AO_SIZE, AO_SIZE, &clear[0][0][0]));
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
