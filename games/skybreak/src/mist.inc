// Make a small volume atlas once per scene. Each column is a separate
// turbulent air mass, each row a horizontal slice through that mass.
enum { FIELDS = 5, LEVELS = 7, TILE = 112, ATLAS_W = FIELDS * TILE, ATLAS_H = LEVELS * TILE };
static unsigned char mistMap[ATLAS_H][ATLAS_W][4];
static float lattice[32][32][32];
static float mixMist(float a, float b, float f) { return a + (b - a) * f; }
static float smoothMist(float t) {
  t = fminf(1, fmaxf(0, t));
  return t * t * (3 - 2 * t);
}
static float noise3(float x, float y, float z) {
  int i = (int)x, j = (int)y, k = (int)z;
  float u = smoothMist(x - i), v = smoothMist(y - j), w = smoothMist(z - k);
  float layer[2];
  for (int d = 0; d < 2; d++) {
    float *a = lattice[(k + d) & 31][j & 31], *b = lattice[(k + d) & 31][(j + 1) & 31];
    layer[d] = mixMist(mixMist(a[i & 31], a[(i + 1) & 31], u), mixMist(b[i & 31], b[(i + 1) & 31], u), v);
  }
  return mixMist(layer[0], layer[1], w);
}
static void mistAtlas(void) {
  seed = 8972 + route;
  for (int z = 0; z < 32; z++)
    for (int y = 0; y < 32; y++)
      for (int x = 0; x < 32; x++)
        lattice[z][y][x] = rnd() - .5f;
  for (int f = 0; f < FIELDS; f++) {
    float x0 = 8 + 21 * rnd(), z0 = 9 + 17 * rnd(), y0 = 4 + 13 * rnd();
    for (int l = 0; l < LEVELS; l++)
      for (int j = 0; j < TILE; j++)
        for (int i = 0; i < TILE; i++) {
          float u = 2.f * i / (TILE - 1) - 1, v = 2.f * j / (TILE - 1) - 1, h = (l - 3) / 3.f;
          float x = x0 + 2.8f * u + .44f * h, y = y0 + h, z = z0 + 2.15f * v;
          // Billows lean away from the slope and thin at different
          // heights across the plume. Warp all octaves together.
          float curl = noise3(.82f * x, .77f * y, 1.41f * z);
          float fold = noise3(1.23f * z, .74f * x, 1.89f * y);
          x += .68f * fold;
          z += .85f * curl;
          y += .34f * fold + .46f * curl;
          float shape = .388f - u * u * .62f - v * v * .64f - h * h * .32f + .22f * curl;
          float amp = 1.04f;
          for (int octave = 0; octave < 5; octave++) {
            shape += amp * noise3(x, y, z);
            x = 2.13f * x + 1.4f;
            y = 2.04f * y;
            z = 2.19f * z + .85f;
            amp *= .59f;
          }
          float density =
              smoothMist((shape - .079f) * 1.82f) * smoothMist((1 - u * u - v * v - .91f * h * h) * 5);
          unsigned char *p = mistMap[l * TILE + j][f * TILE + i];
          p[3] = (unsigned char)(density * 255);
        }
    // Integrate optical depth towards this valley's sun. Higher wisps
    // stay bright and denser folds pick up the colour of the open sky.
    for (int l = 0; l < LEVELS; l++)
      for (int j = 0; j < TILE; j++)
        for (int i = 0; i < TILE; i++) {
          unsigned char *p = mistMap[l * TILE + j][f * TILE + i];
          float depth = 0;
          for (int k = l + 1; k < LEVELS; k++) {
            int a = i + (int)(3 * (k - l) * day.direction.x / day.direction.y);
            int b = j + (int)(5 * (k - l) * day.direction.z / day.direction.y);
            if ((unsigned)a < TILE && (unsigned)b < TILE)
              depth += mistMap[k * TILE + b][f * TILE + a][3] / 255.f;
          }
          float direct = .53f / (1 + .58f * depth);
          p[0] = 255 * fminf(1, day.sky.r + direct * day.beam.r);
          p[1] = 255 * fminf(1, day.sky.g + direct * day.beam.g);
          p[2] = 255 * fminf(1, day.sky.b + direct * day.beam.b);
        }
  }
}
static t3_texture *mistVolume;
static t3_material *condensation;
static void prepareMist(void) {
  static const cw_surface_param inputs[] = {{"layers", CW_SURFACE_TEXTURE}, {"sun", CW_SURFACE_VEC3}};
  if (!cw_surface_register(&(cw_surface_desc){.name = "sbmist", .params = inputs, .param_count = 2}))
    CW_FATAL("Cannot register valley mist");
}
static void releaseMist(void) {
  cw_surface_remove(condensation, "sbmist");
  t3_release(condensation);
  t3_release(mistVolume);
}
// Render only the entry face of each bounding box. Separate bounds let
// the renderer cull distant cells and composite the remainder back to front.
static void vapour(P center, float width, float height, float depth, float slant, int field, int flip) {
  static const unsigned char order[] = {0, 2, 3, 0, 3, 1, 4, 5, 7, 4, 7, 6, 0, 4, 6, 0, 6, 2,
                                        1, 3, 7, 1, 7, 5, 0, 1, 5, 0, 5, 4, 2, 6, 7, 2, 7, 3};
  P corners[36];
  float plume[36][4], basis[36][4];
  for (int i = 0; i < 36; i++) {
    int q = order[i];
    float x = q & 1 ? width : -width, y = q & 2 ? height : -height, z = q & 4 ? depth : -depth;
    corners[i] = add(center, PT(x, y, z + slant * x));
    float *p = plume[i], *b = basis[i];
    p[0] = center.x;
    p[1] = center.y;
    p[2] = center.z;
    p[3] = field;
    b[0] = (flip & 1 ? -1 : 1) / width;
    b[1] = 1 / height;
    b[2] = (flip & 2 ? -1 : 1) / depth;
    b[3] = slant;
  }
  t3_geometry *geo = t3_geometry_new();
  t3_attribute *a = t3_attribute_new(T3_FLOAT32, corners, 36, 3);
  t3_geometry_set_attribute(geo, T3_ATTR_POSITION, a);
  t3_release(a);
  a = t3_attribute_new(T3_FLOAT32, plume, 36, 4);
  t3_geometry_set_named_attribute(geo, "plume", a);
  t3_release(a);
  a = t3_attribute_new(T3_FLOAT32, basis, 36, 4);
  t3_geometry_set_named_attribute(geo, "basis", a);
  t3_release(a);
  t3_mesh *mesh = t3_mesh_new(geo, condensation);
  t3_object_add((t3_object *)world, (t3_object *)mesh);
  t3_release(geo);
  t3_release(mesh);
}
static void clouds(int end) {
  mistAtlas();
  condensation = t3_mesh_lambert_material_new(0xffffff);
  condensation->transparent = true;
  condensation->depth_write = condensation->fog = false;
  if (!cw_surface_apply(condensation, "sbmist"))
    CW_FATAL("Cannot apply valley mist");
  mistVolume = t3_data_texture_new(ATLAS_W, ATLAS_H, &mistMap[0][0][0]);
  mistVolume->flip_y = false;
  mistVolume->min_filter = mistVolume->mag_filter = T3_LINEAR;
  mistVolume->wrap_s = mistVolume->wrap_t = T3_CLAMP_TO_EDGE;
  cw_surface_set_texture(condensation, "sbmist", "layers", mistVolume);
  cw_surface_set(condensation, "sbmist", "sun", (float[]){day.direction.x, day.direction.y, day.direction.z},
                 3);
  seed = 348821 + route;
  int last = -1;
  for (float s = 8; s < end + 120; s += 43 + 102 * rnd()) {
    int side = rnd() < .5f ? 1 : -1;
    float width = 64 + 68 * rnd(), depth = 40 + 42 * rnd(), thickness = 3 + 5 * rnd();
    int field = (int)(rnd() * FIELDS);
    if (field == last)
      field = (field + 1) % FIELDS;
    last = field;
    P center = add(centerline(s),
                   PT(side * (width * .86f + 10 + 38 * rnd()), elevation(route, s) - 58 - 100 * rnd(), 0));
    if (route == CROWNLINE) {
      center = add(centerline(s), lateral(crownAxis(s), side * (width + 95 + 155 * rnd())));
      center.y = elevation(route, s) - 178 - 130 * rnd();
    }
    float slant = rnd() - .5f;
    vapour(center, width, thickness * 3.2f, depth, slant, field, (seed >> 12) & 3);
  }
}
