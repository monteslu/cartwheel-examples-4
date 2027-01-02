// The channel is seen from a different bearing at every bend. Each
// island has its own ridge line and strike, width and slope.
// Keep shore vertices at the water plane in the direct and mirror pass.
typedef struct {
  float x, s, span, width, rise, bearing, toe;
  float crest[9];
} Sounding;
static const Sounding islands[] = {
    {2787, -674, 1042, 426, 222, .237f, .113f, {0, .18f, .33f, .58f, .48f, .967f, .61f, .29f, 0}},
    {2431, 1116, 862, 434, 191, -.219f, .56f, {0, .367f, .806f, .648f, .73f, .97f, .288f, .351f, 0}},
    {1685, -1197, 406, 161, 188, -.267f, .366f, {0, .17f, .326f, .989f, .671f, .477f, .559f, .288f, 0}},
    {1658, 482, 301, 156, 116, .549f, .433f, {0, .216f, .541f, .718f, .322f, .391f, .248f, .087f, 0}},
    {1164, 1344, 331, 211, 133, -.474f, .277f, {0, .293f, .581f, .885f, .727f, .71f, .443f, .314f, 0}},
    {692, 229, 75, 51, 54, .287f, .639f, {0, .56f, .981f, .629f, .323f, .136f, .218f, .477f, 0}},
    {494, -152, 58, 27, 56, .681f, .962f, {0, .25f, .36f, .84f, .986f, .724f, .322f, .11f, 0}},
    {478, -210, 16, 9, 25, .782f, .941f, {0, .112f, .348f, .724f, .887f, .466f, .4f, .236f, 0}},
    {790, 610, 67, 44, 45, -.366f, .79f, {0, .335f, .619f, .743f, .754f, .661f, .345f, .083f, 0}},
    {728, 1628, 82, 48, 47, .52f, .68f, {0, .073f, .367f, .549f, .558f, .947f, .314f, .09f, 0}},
};
enum { ISLANDS = sizeof islands / sizeof *islands };
static t3_object *outerRocks;
static P shoreline(int island, float u, float v, Tint *tint) {
  const Sounding *land = &islands[island];
  float seed = 43.31f * island + 15.78f;
  float along = u * 8;
  int k = along >= 8 ? 7 : (int)along;
  float h = land->crest[k] + (land->crest[k + 1] - land->crest[k]) * ease(along - k);
  float radius = sqrtf(fmaxf(0, 4 * u * (1 - u)));
  float arm = terrain(seed + u * 6, 2.16f);
  float scale = .918f + .132f * terrain(u * 10.3f, seed) + .047f * terrain(u * 27.4f, seed + .166f);
  float slot = terrain(seed + u * 17.2f + v * .38f, v * 2.26f);
  float shatter = terrain(seed * .49f + u * 59.3f - v * 1.63f, v * 4.79f);
  float talus = terrain(seed + u * 139.3f + v * 8.7f, v * 12.56f);
  float ridge = terrain(u * 9.12f, seed * .872f) * .239f;
  float d = (v - ridge) / (1 - copysignf(1, v - ridge) * ridge);
  float side = fabsf(d);
  float up = v < ridge ? 1 + land->toe * 3.92f : 1.1f;
  float slope = 1 - powf(fminf(1, side), up);
  float rill = .12f * slot + .075f * shatter + .042f * talus;
  float alt = land->rise * h * fmaxf(.043f, slope * (1 + rill) + .18f * slot * ease(1 - side));
  alt *= ease((1 - fabsf(v)) / .108f);
  // Cut through each face in three directions. A constant offset down
  // a whole transect creates identical flutes right down to the shore.
  float slab = .061f * terrain(seed + u * 22.6f, .74f + v * 2.71f);
  float cap = .023f * terrain(u * 47.9f + v * 3.94f, seed + v * 7.21f);
  float split = .012f * terrain(seed * .62f + u * 106.4f + v * 1.37f, 2.81f + v * 13.9f);
  float across = land->width * (radius * (v * scale + slab + cap + split) + .233f * arm);
  float station = land->span * (2 * u - 1);
  float sinA = sinf(land->bearing), cosA = cosf(land->bearing);
  float x = land->x + sinA * station + cosA * across;
  float s = land->s + cosA * station - sinA * across;
  *tint = (Tint){slot * .5f + .5f, shatter * .5f + .5f, alt / land->rise};
  return quay(x, alt, s);
}
static void makeRidge(int i) {
  // More samples along the fractured leading edge than the sheltered
  // far slope. Offset the interior vertices to break up regular grids.
  enum { ROWS = 26 };
  P a[ROWS + 1], b[ROWS + 1];
  Tint x[ROWS + 1], y[ROWS + 1];
  int columns = i < 2 ? 207 : i < 5 ? 147 : i == 7 ? 37 : 79;
  for (int k = 0; k <= columns; k++) {
    for (int j = 0; j <= ROWS; j++) {
      bool end = !k || k == columns, rim = !j || j == ROWS;
      float u = (k + (end ? 0 : .32f * rand2(i * 193 + k, i + 476))) / columns;
      float v = (j + (rim ? 0 : .29f * rand2(i * 487 + j, k + 333))) / (float)ROWS;
      v = j == 0 ? -1 : j == ROWS ? 1 : v < .61f ? v / .61f - 1 : (v - .61f) / .39f;
      b[j] = shoreline(i, u, v, &y[j]);
    }
    if (k) {
      for (int j = 0; j < ROWS; j++) {
        if (k > 1) {
          vertex(a[j], x[j], 0, 0);
          vertex(a[j + 1], x[j + 1], 0, 0);
          vertex(b[j + 1], y[j + 1], 0, 0);
        }
        if (k < columns) {
          vertex(a[j], x[j], 0, 0);
          vertex(b[j + 1], y[j + 1], 0, 0);
          vertex(b[j], y[j], 0, 0);
        }
      }
    }
    memcpy(a, b, sizeof a);
    memcpy(x, y, sizeof x);
  }
}
static void outerIslands(void) {
  static const cw_surface_param params[] = {{"sun", CW_SURFACE_VEC3},
                                            {"grain", CW_SURFACE_TEXTURE},
                                            {"stone", CW_SURFACE_TEXTURE},
                                            {"squall", CW_SURFACE_VEC2}};
  material(MARINE);
  parent = outerRocks = mount((t3_object *)world, 0, 0, 0);
  portPaint = layer("fsshelf", params, 4);
  direction("fsshelf", "sun", sun);
  cw_surface_set_texture(portPaint, "fsshelf", "grain", grain);
  cw_surface_set_texture(portPaint, "fsshelf", "stone", cw_res_texture(surface[ROCK]));
  coating = 0;
  for (int i = 0; i < ISLANDS; i++)
    makeRidge(i);
  flush();
  reflectGroup(outerRocks);
  t3_release(portPaint);
}
