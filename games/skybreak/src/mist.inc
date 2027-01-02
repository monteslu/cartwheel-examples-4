// Make a small volume atlas once per scene. Each column is a separate
// turbulent air mass, each row a horizontal slice through that mass.
// At most 2700 m with at least 43 m between centres. All fields fit
// in one 6336-pixel-wide texture, including the end of the longest ride.
enum { MAX_WISPS = (2700 + 120) / 43 + 1, LEVELS = 15, TILE = 96 };
typedef struct {
  P center;
  float width, height, depth, slant;
  int flip;
} Wisp;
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
static t3_texture *mistAtlas(int count, const Wisp *wisps) {
  unsigned saved = seed;
  int stride = count * TILE;
  t3_texture *atlas = t3_data_texture_new(stride, LEVELS * TILE, NULL);
  seed = 8972 + route;
  for (int z = 0; z < 32; z++)
    for (int y = 0; y < 32; y++)
      for (int x = 0; x < 32; x++)
        lattice[z][y][x] = rnd() - .5f;
  for (int f = 0; f < count; f++) {
    Wisp w = wisps[f];
    int signX = w.flip & 1 ? -1 : 1, signZ = w.flip & 2 ? -1 : 1;
    // Project the sky ray through this sheared volume, one vertical slice at a time.
    float step = (TILE - 1) * w.height / ((LEVELS - 1) * day.direction.y);
    float du = signX * step * day.direction.x / w.width;
    float dv = signZ * step * (day.direction.z - w.slant * day.direction.x) / w.depth;
    uint8_t *column = atlas->pixels + 4 * f * TILE;
    float x0 = 8 + 21 * rnd(), z0 = 9 + 17 * rnd(), y0 = 4 + 13 * rnd();
    for (int l = 0; l < LEVELS; l++)
      for (int j = 0; j < TILE; j++)
        for (int i = 0; i < TILE; i++) {
          float u = 2.f * i / (TILE - 1) - 1, v = 2.f * j / (TILE - 1) - 1, h = 2.f * l / (LEVELS - 1) - 1;
          float x = x0 + 2.8f * u + .44f * h, y = y0 + h, z = z0 + 2.15f * v;
          // Billows lean away from the slope and thin at different
          // heights across the plume. Warp all octaves together.
          float curl = noise3(.82f * x, .77f * y, 1.41f * z);
          float fold = noise3(1.23f * z, .74f * x, 1.89f * y);
          x += .68f * fold;
          z += .85f * curl;
          y += .34f * fold + .46f * curl;
          // Moist air wells up in separate columns. Slice away dry
          // channels between them, and shear the cloud base downslope.
          float columnar = noise3(x * 1.73f, y * .73f, z * 1.36f);
          float base = h + .09f * u - .21f * fold;
          float shape = .322f - u * u * .55f - v * v * .61f - base * base * .34f +
                        .35f * curl + .47f * columnar;
          float amp = 1.04f;
          for (int octave = 0; octave < 5; octave++) {
            shape += amp * noise3(x, y, z);
            x = 2.13f * x + 1.4f;
            y = 2.04f * y;
            z = 2.19f * z + .85f;
            amp *= .644f;
          }
          float density =
              smoothMist((shape - .123f) * 2.69f) * smoothMist((1 - u * u - v * v - h * h) * 4.2f) *
              smoothMist((base + .68f) * 3.73f);
          uint8_t *p = column + 4 * ((l * TILE + j) * stride + i);
          p[3] = (unsigned char)(density * 255);
        }
    // The shading ray travels further between layers at sunset.
    // Use the same extinction per metre as sbmist and include
    // the sunward half of the cell containing the sample.
    float opticalStep = .0196f * 2 * w.height / ((LEVELS - 1) * day.direction.y);
    // Reconstruct broken light and the ridge penumbra within each wisp.
    // Neighbouring texels share the same distant skyline.
    enum { GRID = 12 };
    for (int l = 0; l < LEVELS; l++) {
      float visible[GRID + 1][GRID + 1];
      for (int z = 0; z <= GRID; ++z) {
        for (int x = 0; x <= GRID; ++x) {
          float dx = signX * w.width * (2.f * x / GRID - 1);
          float dz = signZ * w.depth * (2.f * z / GRID - 1) + w.slant * dx;
          P sample = add(w.center, PT(dx, w.height * (2.f * l / (LEVELS - 1) - 1), dz));
          visible[z][x] = cloudCover(sample);
        }
      }
      for (int j = 0; j < TILE; j++)
        for (int i = 0; i < TILE; i++) {
          uint8_t *p = column + 4 * ((l * TILE + j) * stride + i);
          float u = i * (float)GRID / (TILE - 1), v = j * (float)GRID / (TILE - 1);
          int x = i == TILE - 1 ? GRID - 1 : (int)u, z = j == TILE - 1 ? GRID - 1 : (int)v;
          float a0 = mixMist(visible[z][x], visible[z][x + 1], u - x);
          float a1 = mixMist(visible[z + 1][x], visible[z + 1][x + 1], u - x);
          float sun = mixMist(a0, a1, v - z);
          float depth = p[3] / 510.f;
          float columnDepth = depth;
          for (int k = l + 1; k < LEVELS; k++) {
            uint8_t *row = column + 4 * k * TILE * stride;
            columnDepth += row[4 * (j * stride + i) + 3] / 255.f;
            float x = i + (k - l) * du, z = j + (k - l) * dv;
            if (x < 0 || z < 0 || x >= TILE - 1 || z >= TILE - 1)
              continue;
            int a = (int)x, b = (int)z;
            uint8_t *top = row + 4 * (b * stride + a), *below = top + 4 * stride;
            depth += mixMist(mixMist(top[3], top[7], x - a), mixMist(below[3], below[7], x - a),
                             z - b) / 255.f;
          }
          float tau = opticalStep * depth;
          // Keep multiple-scattered light in the core. Let the low sun
          // colour the rim before storing the result in the 8-bit atlas.
          float transmission = 1 / (1 + tau * (1 + .65f * tau));
          float direct = (.295f + .14f * day.direction.y) * sun * (.11f + .89f * transmission);
          // Light from the open sky penetrates farther than the warm
          // slanting beam. Keep the underside cool even at low sun.
          float ambient = .47f + .63f / (1 + columnDepth * day.direction.y * opticalStep);
          p[0] = 255 * fminf(1, day.sky.r * ambient + direct * day.beam.r);
          p[1] = 255 * fminf(1, day.sky.g * ambient + direct * day.beam.g);
          p[2] = 255 * fminf(1, day.sky.b * ambient + direct * day.beam.b);
        }
    }
  }
  seed = saved;
  return atlas;
}
static t3_texture *mistVolume;
static t3_material *condensation;
static void prepareMist(void) {
  static const cw_surface_param inputs[] = {
      {"layers", CW_SURFACE_TEXTURE}, {"sun", CW_SURFACE_VEC4}, {"wind", CW_SURFACE_FLOAT}};
  if (!cw_surface_register(&(cw_surface_desc){.name = "sbmist", .params = inputs, .param_count = 3}))
    CW_FATAL("Cannot register valley mist");
}
static void releaseMist(void) {
  cw_surface_remove(condensation, "sbmist");
  t3_release(condensation);
  t3_release(mistVolume);
}
// Render only the entry face of each bounding box. Separate bounds let
// the renderer cull distant cells and composite the remainder back to front.
static t3_object *vapour(P center, float width, float height, float depth, float slant, int field, int flip) {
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
  return (t3_object *)mesh; // Retained by the scene.
}
// Broken banks of scud trace the outside of Crownline. The high shreds
// hang below the lips, with deeper, thicker clouds down over the valley.
// These are world coordinates. Keep the trail clear even in the troughs.
static int inversion(Wisp *to, int count) {
  const Wisp banks[] = {
      {PT(-132, -247, -322), 108, 23, 88, -.37f, 1},   {PT(-428, -632, -721), 327, 81, 212, .25f, 3},
      {PT(188, -386, -681), 94, 19, 124, .49f, 2},     {PT(374, -801, -1236), 410, 76, 186, -.56f, 0},
      {PT(699, -397, -881), 109, 36, 63, -.52f, 1},    {PT(882, -595, -981), 168, 48, 125, .04f, 2},
      {PT(1230, -1044, -1428), 389, 95, 298, .13f, 1}, {PT(1392, -741, -720), 92, 26, 71, .41f, 0},
      {PT(1672, -953, -692), 182, 55, 100, -.16f, 1},  {PT(2123, -1185, -351), 237, 61, 284, .59f, 2},
      {PT(1816, -1103, -11), 86, 31, 118, -.68f, 3},   {PT(1986, -1288, 137), 146, 39, 194, .33f, 0},
      {PT(1772, -1325, 578), 69, 21, 129, .74f, 2},    {PT(2020, -1391, 1032), 253, 47, 191, -.64f, 1},
  };
  int n = (int)(sizeof banks / sizeof banks[0]);
  if (count + n > MAX_WISPS)
    CW_FATAL("Crownline inversion exceeds atlas size");
  memcpy(to + count, banks, sizeof banks);
  return count + n;
}
// A broken front left on the headwall after the shower. Keep the
// near edges outside the racing line and the external camera rig.
static const Wisp scud[] = {
    {{724, -329, -930}, 176, 45, 128, -.24f, 2}, {{674, -267, -795}, 62, 13, 43, -.33f, 1},
    {{880, -490, -827}, 101, 31, 81, .39f, 3},   {{1038, -543, -944}, 188, 59, 175, .21f, 2},
    {{1128, -578, -776}, 78, 18, 49, .51f, 0},
};
enum { SCUD = sizeof scud / sizeof scud[0] };
static t3_object *showers[SCUD];
static void clouds(int end) {
  Wisp wisps[MAX_WISPS];
  seed = 348821 + route;
  int count = 0;
  for (float s = 8; s < end + 120; s += 43 + 102 * rnd()) {
    if (count >= MAX_WISPS)
      CW_FATAL("Valley mist exceeds atlas size");
    int side = rnd() < .5f ? 1 : -1;
    float width = 64 + 68 * rnd(), depth = 40 + 42 * rnd(), thickness = 3 + 5 * rnd();
    (void)rnd(); // Preserve positions after retiring the shared field index.
    P center = add(centerline(s),
                   PT(side * (width * .86f + 10 + 38 * rnd()), elevation(route, s) - 58 - 100 * rnd(), 0));
    if (route == CROWNLINE) {
      center = add(centerline(s), lateral(crownAxis(s), side * (width + 95 + 155 * rnd())));
      center.y = elevation(route, s) - 178 - 130 * rnd();
    }
    float slant = rnd() - .5f;
    wisps[count++] = (Wisp){center, width, thickness * 3.2f, depth, slant, (seed >> 12) & 3};
  }
  int front = MAX_WISPS;
  if (route == CROWNLINE) {
    front = count = inversion(wisps, count);
    if (count + SCUD > MAX_WISPS)
      CW_FATAL("Spent shower exceeds atlas size");
    memcpy(wisps + count, scud, sizeof scud);
    count += SCUD;
  }
  condensation = t3_mesh_lambert_material_new(0xffffff);
  condensation->transparent = true;
  condensation->depth_write = condensation->fog = false;
  if (!cw_surface_apply(condensation, "sbmist"))
    CW_FATAL("Cannot apply valley mist");
  mistVolume = mistAtlas(count, wisps);
  mistVolume->flip_y = false;
  mistVolume->min_filter = mistVolume->mag_filter = T3_LINEAR;
  mistVolume->wrap_s = mistVolume->wrap_t = T3_CLAMP_TO_EDGE;
  cw_surface_set_texture(condensation, "sbmist", "layers", mistVolume);
  cw_surface_set(condensation, "sbmist", "sun",
                 (float[]){day.direction.x, day.direction.y, day.direction.z, 1.f / count}, 4);
  for (int i = 0; i < count; i++) {
    Wisp w = wisps[i];
    t3_object *cloud = vapour(w.center, w.width, w.height, w.depth, w.slant, i, w.flip);
    if (i >= front)
      showers[i - front] = cloud;
  }
}
