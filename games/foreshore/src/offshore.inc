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
    // Back ranges on the far side of the sound. Leave the low pass
    // between them open to the late sun as the road turns south.
    {3423, -1819, 853, 219, 331, -.149f, .378f, {0, .56f, .496f, .71f, .69f, .948f, .325f, .137f, 0}},
    {3467, 698, 1173, 233, 358, .082f, .827f, {0, .327f, .479f, .991f, .691f, .718f, .227f, .146f, 0}},
    {2863, 2324, 713, 262, 221, .524f, .429f, {0, .26f, .141f, .374f, .386f, .647f, .95f, .502f, 0}},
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
  // Keep the offset smaller than the narrowest shelf on the far shore.
  // A larger step folds two triangles back underneath their neighbours.
  float relief = .812f;
  // A broad toe runs out beneath projecting ribs. Shift the whole
  // cross-section so opposing coves keep a consistent line of strike.
  float spur = .143f * terrain(seed + u * 15.21f, 8.37f) + .071f * terrain(u * 38.71f, seed - 2.361f);
  float spit = ease((land->span - 78) / 294) * radius * spur;
  float across = land->width * (radius * (v * scale + relief * (slab + cap + split)) + .233f * arm + spit);
  float station = land->span * (2 * u - 1);
  float sinA = sinf(land->bearing), cosA = cosf(land->bearing);
  float x = land->x + sinA * station + cosA * across;
  float s = land->s + cosA * station - sinA * across;
  *tint = (Tint){slot * .5f + .5f, shatter * .5f + .5f, alt / land->rise};
  return quay(x, alt, s);
}
// A wider ridge needs shorter transects to keep the skyline detailed.
// Adjacent transects share normals across their interior diagonals.
// This keeps the fracture lines continuous right down to the water.
enum { REEF_ROWS = 54, REEF_COLS = 409, REEF_POINTS = (REEF_ROWS + 1) * (REEF_COLS + 1) };
static void drawRidge(int points, const uint16_t *grid, int length, const P *normals, const t3_vec4 *tint);
static void makeRidge(int i) {
  _Static_assert(REEF_POINTS <= UINT16_MAX && REEF_POINTS <= MAXV, "Ridge staging too small");
  static P normals[REEF_POINTS];
  static t3_vec4 tints[REEF_POINTS];
  static uint16_t grid[REEF_ROWS * REEF_COLS * 6];
  int columns = i < 2 || i >= 10 ? REEF_COLS : i < 5 ? 319 : i == 7 ? 73 : 151;
  int points = (columns + 1) * (REEF_ROWS + 1);
  int length = 0;
  memset(normals, 0, points * sizeof *normals);
  for (int k = 0; k <= columns; k++) {
    for (int j = 0; j <= REEF_ROWS; j++) {
      bool end = !k || k == columns, rim = !j || j == REEF_ROWS;
      float u = (k + (end ? 0 : .32f * rand2(i * 193 + k, i + 476))) / columns;
      float v = (j + (rim ? 0 : .29f * rand2(i * 487 + j, k + 333))) / (float)REEF_ROWS;
      v = j == 0 ? -1 : j == REEF_ROWS ? 1 : v < .61f ? v / .61f - 1 : (v - .61f) / .39f;
      int a = k * (REEF_ROWS + 1) + j;
      Tint tint;
      xyz[a] = shoreline(i, u, v, &tint);
      tints[a] = (t3_vec4){tint.r, tint.g, tint.b, 0};
      if (k && j) {
        int b = a - REEF_ROWS - 1;
        if (k > 1) {
          grid[length++] = b - 1;
          grid[length++] = b;
          grid[length++] = a;
        }
        if (k < columns) {
          grid[length++] = b - 1;
          grid[length++] = a;
          grid[length++] = a - 1;
        }
      }
    }
  }
  for (int k = 0; k < length; k += 3) {
    int a = grid[k], b = grid[k + 1], c = grid[k + 2];
    contour(xyz[a], xyz[b], xyz[c], false);
    P face = cross(t3_vec3_sub(xyz[b], xyz[a]), t3_vec3_sub(xyz[c], xyz[a]));
    normals[a] = add(normals[a], face);
    normals[b] = add(normals[b], face);
    normals[c] = add(normals[c], face);
  }
  for (int k = 0; k < points; ++k)
    normals[k] = dot(normals[k], normals[k]) < 1.e-10f ? PT(0, 1, 0) : unit(normals[k]);
  drawRidge(points, grid, length, normals, tints);
}
static void drawRidge(int points, const uint16_t *grid, int length, const P *normals, const t3_vec4 *tint) {
  t3_geometry *geo = t3_geometry_new();
  t3_attribute *index = t3_attribute_new(T3_UINT16, grid, length, 1);
  t3_geometry_set_index(geo, index);
  t3_release(index);
  t3_attribute *pos = t3_attribute_new(T3_FLOAT32, xyz, points, 3);
  t3_geometry_set_attribute(geo, T3_ATTR_POSITION, pos);
  t3_release(pos);
  named(geo, "marine", tint, points, 4);
  named(geo, "pierNormal", normals, points, 3);
  t3_mesh *mesh = t3_mesh_new(geo, portPaint);
  t3_object_add(parent, mesh);
  t3_release(mesh);
  t3_release(geo);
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
