// Project each rider's light-space render target onto the same grid
// as the tread. Ambient tyre contact uses a smaller analytical mask.
enum { RES = 384, ROWS = 24, MAX_COLS = 26, SHADOW_VERTS = ROWS * MAX_COLS * 6 };
static int contactCols(void) { return 8 + cuts(-1) + cuts(1); }
static int contactCentre(void) { return 4 + cuts(-1); }
static P shadowX, shadowY;
// The riding lens stores distance to the surface in scene alpha.
// A wet glint or the projected silhouette changes the light reaching
// the lens, but it must leave that distance intact.
static void coatGround(t3_material *m) {
  m->blending = T3_CUSTOM_BLENDING;
  m->blend_src = T3_SRC_ALPHA_FACTOR;
  m->blend_dst = T3_ONE_MINUS_SRC_ALPHA_FACTOR;
  m->blend_equation = m->blend_equation_alpha = T3_ADD_EQUATION;
  m->blend_src_alpha = T3_ZERO_FACTOR;
  m->blend_dst_alpha = T3_ONE_FACTOR;
}
static t3_mesh *projectionMesh(t3_texture *map) {
  material(PUFF);
  opacity = .6f;
  memset(xyz, 0, SHADOW_VERTS * sizeof(*xyz));
  memset(uv, 0, SHADOW_VERTS * sizeof(*uv));
  for (int i = 0; i < SHADOW_VERTS; ++i)
    rgb[i] = (Tint){.014f, .026f, .055f};
  n = SHADOW_VERTS;
  t3_mesh *mesh = (t3_mesh *)flush();
  coatGround(mesh->materials[0]);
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
// The light and contact passes for all four bikes project onto the
// same quarter-metre rows. Only the UVs depend on the rider. Keep a
// window of the actual surface around the pack so the second tyre or
// the next bike does not evaluate the entire mountain profile again.
enum { RECEIVER_ROWS = 512 };
typedef struct {
  int mountain, quarter;
  bool open;
  float across[MAX_COLS + 1];
  P points[MAX_COLS + 1];
} Receiver;
static Receiver *receiverAt(int quarter, int cols) {
  static Receiver grid[RECEIVER_ROWS];
  Receiver *row = grid + (unsigned)quarter % RECEIVER_ROWS;
  if (row->mountain != route + 1 || row->quarter != quarter) {
    float t = .25f * quarter;
    row->mountain = route + 1;
    row->quarter = quarter;
    row->open = !washout(t - .125f);
    for (int i = 0; i <= cols; i++) {
      float x = trailColumn(t, i);
      row->across[i] = x;
      row->points[i] = ground(t, x);
      row->points[i].y += .009f;
    }
  }
  return row;
}
static void projectShadow(t3_mesh *mesh, P origin, float s) {
  // Match the terrain's exact triangles so the contact patch follows
  // ruts and banking and never bridges the open air between ledges.
  t3_geometry *geo = mesh->geometry;
  t3_attribute *pos = geo->attributes[T3_ATTR_POSITION], *coords = geo->attributes[T3_ATTR_UV];
  P *p = pos->array;
  t3_vec2 *st = coords->array;
  int count = 0, cols = contactCols(), first = (int)floorf(s * 4) - ROWS / 2;
  t3_vec2 uvRow[2][MAX_COLS + 1];
  const P *prev = NULL;
  for (int j = 0; j <= ROWS; j++) {
    const Receiver *row = receiverAt(first + j, cols);
    const P *now = row->points;
    t3_vec2 *a = uvRow[1 - j % 2], *b = uvRow[j % 2];
    for (int i = 0; i <= cols; i++) {
      t3_vec2 q = shadowUV(t3_vec3_sub(now[i], origin));
      b[i] = (t3_vec2){fminf(.999f, fmaxf(.001f, q.x)), fminf(.999f, fmaxf(.001f, q.y))};
    }
    if (prev && row->open)
      for (int i = 0; i < cols; i++) {
        p[count] = prev[i];
        st[count++] = a[i];
        p[count] = prev[i + 1];
        st[count++] = a[i + 1];
        p[count] = now[i];
        st[count++] = b[i];
        p[count] = now[i];
        st[count++] = b[i];
        p[count] = prev[i + 1];
        st[count++] = a[i + 1];
        p[count] = now[i + 1];
        st[count++] = b[i + 1];
      }
    prev = now;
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
static void tyreShadow(t3_mesh *mesh, float *previous, P origin, float s, float air, float lift,
                       float slide) {
  if (air > .4f)
    return;
  P sunX = shadowX, sunY = shadowY;
  float heading = bearing(s) + .08f * slide;
  float slope = incline(s);
  shadowX = lateral(heading, 2.9f);
  shadowY = add(along(heading, 1.6f * cosf(slope)), PT(0, -1.6f * sinf(slope), 0));
  t3_material *m = mesh->materials[0];
  m->opacity = .81f * (1 - air / .4f);
  // The alpha texture changes only while the front wheel is raised.
  // The geometry still follows the bike and either wheel can lift off.
  if (lift != *previous) {
    *previous = lift;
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
  }
  projectShadow(mesh, origin, s);
  shadowX = sunX;
  shadowY = sunY;
}
