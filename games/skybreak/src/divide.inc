#include "divide.h"
// Preserve the true parallax out to 70 km. The sky pass scales the
// terrain about the eye so it fits the same clip range as the city.
static const float countryScale = .123f;
enum {
  DIVIDE_SPURS = 24,
  DIVIDE_RANGES = 2,
  DIVIDE_SECTORS = DIVIDE_SPURS * DIVIDE_RANGES,
  SECTOR_ANGLE = DIVIDE_SPURS / 2 + 1,
  DIVIDE_BEHIND = -1 - DIVIDE_RANGES * SECTOR_ANGLE,
  DIVIDE_COLUMNS = DIVIDE_RAYS / DIVIDE_SPURS,
  DIVIDE_DEPTH = (DIVIDE_ROWS - 1) / DIVIDE_RANGES,
  DIVIDE_STRIDE = DIVIDE_COLUMNS + 1,
  DIVIDE_VERTICES = (DIVIDE_DEPTH + 1) * DIVIDE_STRIDE
};
_Static_assert(DIVIDE_COLUMNS *DIVIDE_SPURS == DIVIDE_RAYS && DIVIDE_DEPTH * DIVIDE_RANGES == DIVIDE_ROWS - 1,
               "Partial mountain sector");
_Static_assert(DIVIDE_VERTICES < 65535, "Summit indices must fit 16 bits");
typedef struct {
  t3_mesh *mesh;
  P left, right;
  float start, end, peak;
} DivideSector;
static DivideSector divide[DIVIDE_SECTORS];
static t3_material *country;
static cw_res ridges;
static void registerDivide(void) {
  static const cw_surface_param params[] = {{"sun", CW_SURFACE_VEC3},       {"mapBox", CW_SURFACE_VEC4},
                                            {"slopes", CW_SURFACE_TEXTURE}, {"valley", CW_SURFACE_TEXTURE},
                                            {"beds", CW_SURFACE_TEXTURE},   {"field", CW_SURFACE_TEXTURE}};
  if (!cw_surface_register(&(cw_surface_desc){
          .name = "sbdivide", .params = params, .param_count = sizeof params / sizeof params[0]}))
    CW_FATAL("Cannot register the distant ridges");
}
// All sectors share one index buffer. The camera stays inside the
// first ring, so a ray meets each radial strip just once, in order.
// Submit the far strips first. Only the foreground writes depth.
static t3_attribute *divideFaces(void) {
  t3_attribute *indices = t3_attribute_new(T3_UINT16, NULL, 6 * DIVIDE_COLUMNS * DIVIDE_DEPTH, 1);
  uint16_t *idx = indices->array;
  for (int j = DIVIDE_DEPTH - 1; j >= 0; j--) {
    for (int i = 0; i < DIVIDE_COLUMNS; i++) {
      int a = j * DIVIDE_STRIDE + i, b = a + DIVIDE_STRIDE;
      *idx++ = a;
      *idx++ = b;
      *idx++ = a + 1;
      *idx++ = a + 1;
      *idx++ = b;
      *idx++ = b + 1;
    }
  }
  return indices;
}
// Keep the high watershed in the east and behind the start. Across
// the opening drop, the upper valley drains north through a widening
// outlet. Work on the radial survey itself, so each town and island
// stays in place and the horizon still moves as the rider descends.
static float outlet(P dir, float radius) {
  float x = dir.x * radius, z = dir.z * radius;
  float north = -.223f * dir.x - .9748f * dir.z;
  if (north < .28f)
    return 0;
  float bank = tuftField(.000077f * x - 3, .000053f * z);
  float step = tuftField(.000161f * x, .000124f * z + 11.2f);
  float notch = north + .122f * bank + .042f * step;
  return turnProgress((notch - .34f) / .504f) * turnProgress((radius - 7410) / 4230.f);
}
static void raiseSector(int id, const uint8_t *data, const float *radii, t3_attribute *faces) {
  int u = (id % DIVIDE_SPURS) * DIVIDE_COLUMNS, w = (id / DIVIDE_SPURS) * DIVIDE_DEPTH;
  // Each half of the panorama starts on a sector boundary. Two
  // coincident vertices there sample the same texel in the gutters,
  // keeping UV derivatives continuous inside every triangle.
  const int panel = u >= DIVIDE_RAYS / 2;
  DivideSector *part = &divide[id];
  t3_attribute *pos = t3_attribute_new(T3_FLOAT32, NULL, DIVIDE_VERTICES, 3);
  t3_attribute *coords = t3_attribute_new(T3_FLOAT32, NULL, DIVIDE_VERTICES, 3);
  P *v = pos->array;
  P *st = coords->array;
  part->start = radii[w];
  part->end = radii[w + DIVIDE_DEPTH] / cosf(3.14159265359f / DIVIDE_SPURS);
  part->peak = 0;
  for (int i = 0; i <= DIVIDE_COLUMNS; i++) {
    int k = (u + i) % DIVIDE_RAYS;
    P dir = along(6.28318530718f * k / DIVIDE_RAYS, 1);
    if (i == 0)
      part->left = dir;
    if (i == DIVIDE_COLUMNS)
      part->right = dir;
    for (int j = 0; j <= DIVIDE_DEPTH; j++) {
      int row = w + j, off = 2 * (row * DIVIDE_RAYS + k), vertex = j * DIVIDE_STRIDE + i;
      float h = (data[off] + 256 * data[off + 1]) / (float)DIVIDE_STEP;
      float cut = outlet(dir, radii[row]);
      // The plain ends at a second watershed. Keep the original
      // ridgelines, lowering the outer massifs by different amounts
      // according to where each catchment drains.
      float run = radii[row];
      float distant = turnProgress((run - 23400) / 34300);
      float fault = tuftField(.000081f * dir.x * run + 6.2f, .000055f * dir.z * run - 4.1f);
      float foothill = turnProgress(.46f + 1.54f * fault);
      float scale = .068f + .039f * foothill + distant * (.236f + .251f * foothill);
      float terraces = scale * h + (32 + 72 * foothill) * turnProgress(h / 286.f);
      h += cut * (terraces - h);
      part->peak = fmaxf(part->peak, h);
      v[vertex] = PT(dir.x * radii[row], h, dir.z * radii[row]);
      st[vertex] = PT(((u + i) * DIVIDE_X + 65.5f - 3840 * panel) / 3968.f,
                      (row * DIVIDE_Y + 65.5f + 1664 * panel) / 3328.f, cut);
    }
  }
  t3_geometry *geo = t3_geometry_new();
  t3_geometry_set_attribute(geo, T3_ATTR_POSITION, pos);
  t3_geometry_set_named_attribute(geo, "relief", coords);
  t3_geometry_set_index(geo, faces);
  t3_release(pos);
  t3_release(coords);
  part->mesh = t3_mesh_new(geo, country);
  t3_release(geo);
  part->mesh->base.frustum_culled = false;
  t3_object_set_scale(&part->mesh->base, countryScale, countryScale, countryScale);
}
static void buildDivide(void) {
  if (!country) {
    cw_res file = cw_res_load("divide.bin", CW_RES_BINARY);
    const cw_blob *blob = cw_res_blob(file);
    if (!blob || blob->len != 2 * DIVIDE_ROWS * DIVIDE_RAYS)
      CW_FATAL("Skybreak high country profile missing");
    t3_material *mat = t3_mesh_lambert_material_new(0xffffff);
    mat->fog = false;
    mat->depth_write = false;
    mat->side = T3_DOUBLE_SIDE;
    if (!cw_surface_apply(mat, "sbdivide"))
      CW_FATAL("Cannot light the mountain divide");
    const char *atlas = "divide.png";
    cw_res_texture_set_srgb(atlas, false);
    ridges = cw_res_load(atlas, CW_RES_TEXTURE);
    t3_texture *slope = cw_res_texture(ridges);
    slope->wrap_s = T3_REPEAT;
    slope->anisotropy = 8;
    cw_surface_set_texture(mat, "sbdivide", "slopes", slope);
    cw_surface_set_texture(mat, "sbdivide", "valley", cw_res_texture(townImages[4]));
    cw_surface_set_texture(mat, "sbdivide", "beds", cw_res_texture(surface[ROCK]));
    cw_surface_set(mat, "sbdivide", "sun", (float[]){day.direction.x, day.direction.y, day.direction.z}, 3);
    cw_surface_set(mat, "sbdivide", "mapBox", (float[]){TOWN_X, TOWN_Z, TOWN_Y, 1.f / countryScale}, 4);
    cw_surface_set_texture(mat, "sbdivide", "field", soilNoise);
    country = mat;
    float radii[DIVIDE_ROWS];
    for (int j = 0; j < DIVIDE_ROWS; j++)
      radii[j] = DIVIDE_START * powf(DIVIDE_RATIO, j / (float)(DIVIDE_ROWS - 1));
    t3_attribute *faces = divideFaces();
    for (int i = 0; i < DIVIDE_SECTORS; i++)
      raiseSector(i, blob->data, radii, faces);
    t3_release(faces);
    cw_res_release(file);
  }
  for (int i = 0; i < DIVIDE_SECTORS; i++)
    t3_object_add((t3_object *)world, &divide[i].mesh->base);
}
// Bound the horizontal arc between two chords. The far chord passes
// outside the highest-radius vertex, including in the middle of the arc.
static bool visibleSector(const DivideSector *part, P camera, const P *planes) {
  for (int j = 0; j < 4; j++) {
    P n = planes[j];
    float side = fmaxf(n.x * part->left.x + n.z * part->left.z, n.x * part->right.x + n.z * part->right.z);
    float bound = side * (side < 0 ? part->start : part->end) + fmaxf(0, n.y * part->peak);
    if (bound + 2 < n.x * camera.x + n.y * camera.y + n.z * camera.z)
      return false;
  }
  return true;
}
static void moveDivide(P at, P forward, P right, P up) {
  P camera = add(at, PT(-TOWN_X, -TOWN_Y, -TOWN_Z));
  P centre = add(at, mul(camera, -countryScale));
  float slope = tanf(eye->fov * .00872664626f) / eye->zoom;
  P across = mul(forward, slope * eye->aspect), rise = mul(forward, slope);
  P planes[] = {add(across, right), add(across, mul(right, -1)), add(rise, up), add(rise, mul(up, -1))};
  // Within a ring the angle about the city centre changes monotonically
  // away from the camera's sector. Draw from the opposite sector inward.
  float angle = atan2f(camera.x, -camera.z);
  int home = (DIVIDE_SPURS + (int)floorf(angle * DIVIDE_SPURS / 6.28318530718f)) % DIVIDE_SPURS;
  for (int i = 0; i < DIVIDE_SECTORS; i++) {
    t3_object *o = &divide[i].mesh->base;
    o->visible = visibleSector(&divide[i], camera, planes);
    if (!o->visible)
      continue;
    int turns = (i + DIVIDE_SPURS - home) % DIVIDE_SPURS;
    if (turns > DIVIDE_SPURS / 2)
      turns = DIVIDE_SPURS - turns;
    o->render_order = -1 - (i / DIVIDE_SPURS) * SECTOR_ANGLE - turns;
    t3_object_set_position(o, centre.x, centre.y, centre.z);
  }
}
static void freeDivide(void) {
  if (!country)
    return;
  for (int i = 0; i < DIVIDE_SECTORS; i++) {
    t3_release(divide[i].mesh);
    divide[i].mesh = NULL;
  }
  cw_surface_remove(country, "sbdivide");
  t3_release(country);
  country = NULL;
  cw_res_release(ridges);
}
