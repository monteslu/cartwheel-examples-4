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
          float shape = .43f - u * u * .64f - v * v * .72f - h * h * .28f;
          float amp = .95f;
          for (int octave = 0; octave < 5; octave++) {
            shape += amp * noise3(x, y, z);
            x = 2.13f * x + 1.4f;
            y = 2.04f * y;
            z = 2.19f * z + .85f;
            amp *= .54f;
          }
          float density = smoothMist((shape - .08f) * 1.9f) * smoothMist((1 - u * u - v * v) * 4);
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
static void clouds(int end) {
  mistAtlas();
  material(PUFF);
  opacity = .245f;
  seed = 348821 + route;
  for (float s = 8; s < end + 120; s += 43 + 102 * rnd()) {
    int side = rnd() < .5f ? 1 : -1;
    float width = 64 + 68 * rnd(), depth = 40 + 42 * rnd(), thickness = 3 + 5 * rnd();
    int field = (int)(rnd() * FIELDS);
    P center = add(centerline(s),
                   PT(side * (width * .86f + 10 + 38 * rnd()), elevation(route, s) - 58 - 100 * rnd(), 0));
    if (route == CROWNLINE) {
      center = add(centerline(s), lateral(crownAxis(s), side * (width + 95 + 155 * rnd())));
      center.y = elevation(route, s) - 178 - 130 * rnd();
    }
    float slant = rnd() - .5f;
    for (int l = 0; l < LEVELS; l++) {
      P p = add(center, PT(0, (l - 3) * thickness, 0));
      P a = PT(width, 0, slant * width), b = PT(0, 0, depth);
      int start = n;
      panel(add(add(p, mul(a, -1)), mul(b, -1)), add(add(p, a), mul(b, -1)), add(add(p, a), b),
            add(add(p, mul(a, -1)), b), WHITE);
      for (int k = start; k < n; k++) {
        uv[k].x = (field * TILE + .5f + uv[k].x * (TILE - 1)) / ATLAS_W;
        uv[k].y = (l * TILE + .5f + uv[k].y * (TILE - 1)) / ATLAS_H;
      }
    }
  }
  t3_mesh *mesh = (t3_mesh *)flush();
  t3_texture *map = t3_data_texture_new(ATLAS_W, ATLAS_H, &mistMap[0][0][0]);
  map->min_filter = map->mag_filter = T3_LINEAR;
  map->wrap_s = map->wrap_t = T3_REPEAT;
  t3_material_set_map(mesh->materials[0], map);
  t3_release(map);
  opacity = 1;
}
