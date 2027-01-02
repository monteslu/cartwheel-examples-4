// The stream gets its own curving mesh from the spring, across the trail
// and over the precipice. Cells are shorter on the gravel than in flight.
enum { CHUTE = 256, PLUNGE = 160, LANES = 48, STEPS = CHUTE + PLUNGE };
static void prepareRapids(void) {
  static const cw_surface_param inputs[] = {
      {"field", CW_SURFACE_TEXTURE}, {"sun", CW_SURFACE_VEC3},     {"sky", CW_SURFACE_VEC3},
      {"beam", CW_SURFACE_VEC3},     {"bank", CW_SURFACE_VEC3},    {"phase", CW_SURFACE_FLOAT},
      {"rear", CW_SURFACE_VEC4},     {"front", CW_SURFACE_VEC4},   {"lead", CW_SURFACE_VEC4},
      {"axisU", CW_SURFACE_VEC3},    {"axisV", CW_SURFACE_VEC3},   {"player", CW_SURFACE_VEC4},
      {"other", CW_SURFACE_VEC4},    {"bike", CW_SURFACE_TEXTURE}, {"rival", CW_SURFACE_TEXTURE},
      {"third", CW_SURFACE_VEC4},    {"fourth", CW_SURFACE_VEC4},  {"aqua", CW_SURFACE_TEXTURE},
      {"gold", CW_SURFACE_TEXTURE}};
  if (!cw_surface_register(&(cw_surface_desc){.name = "sbrapid",
                                              .moves_vertices = true,
                                              .params = inputs,
                                              .param_count = sizeof inputs / sizeof *inputs}))
    CW_FATAL("Cannot register spring water");
}
static void releaseRapids(void) {
  if (rapids)
    cw_surface_remove(rapids->materials[0], "sbrapid");
  rapids = NULL;
}
static float chuteX(int j) {
  if (j <= CHUTE)
    return 7.65f - 10.45f * j / CHUTE;
  float t = (j - CHUTE) / (float)PLUNGE;
  return -2.8f - t * (6.74f + t * 36.3f);
}
static float fordGradient(float x) { return (fordStage(x + .041f) - fordStage(x - .041f)) / .082f; }
static float runnelSpeed(float x) {
  float grade = fordGradient(x);
  float width = fordWidth(x);
  // Carry water more slowly across the broad, shallow apron between
  // the two sills. Once launched, horizontal velocity is constant.
  float speed = 1.44f / width + 1.27f * grade;
  return speed + turnProgress((-x - 1.35f) / 1.45f) * (7.2f - speed);
}
// Isolated blocks split the flow into narrower jets. In each lee leave a
// long broken wake, and a shorter upstream bow wave on the exposed edge.
typedef struct {
  float x, side, radius;
} Boulder;
static const Boulder grit[] = {{7.81f, -.17f, 1.12f}, {7.26f, .89f, .67f},  {7.03f, -.97f, .84f},
                               {6.33f, .42f, .42f},   {5.91f, -.88f, .48f}, {5.17f, .92f, .62f},
                               {4.84f, -.67f, .38f},  {4.12f, .41f, .23f},  {3.81f, -.63f, .25f},
                               {3.38f, .72f, .37f},   {3.21f, -.21f, .21f}, {-2.05f, .67f, .32f}};
enum { BLOCKS = sizeof grit / sizeof *grit };
#include "shingle.inc"
static void springRocks(void) {
  material(ROCK);
  unsigned saved = seed;
  seed = 0xb834e7u;
  for (int i = 0; i < BLOCKS; ++i) {
    Boulder b = grit[i];
    float r = b.radius;
    P base = waterPoint(b.x, runnel(b.x) + b.side, fordStage(b.x) - .27f * r);
    rootedBlock(base, PT(0, 1, 0), springBank, r, rnd() * 1.47f, .49f + .26f * r);
  }
  // Slabs breaking through the banks follow the actual triangles of
  // the chute, including its vertical faces. Cluster fragments along
  // joints. Keep deeper gaps between the tongues of fresh scree.
  for (int i = 0; i < 2700; i++) {
    float s = 98.6f + 6.63f * rnd(), row = 5.79f * rnd();
    P tangent, normal;
    P base = bankBlock(s, 1, row, &tangent, &normal);
    P d = t3_vec3_sub(base, springOrigin);
    float x = dot(d, springBank), z = dot(d, springRun);
    if (x > 7.93f || x < 2.34f)
      continue;
    float edge = fordMargin(base);
    if (edge < -.41f || edge > .93f)
      continue;
    float clump = tuftField(x * 1.46f + 31, z * .86f - x * .64f);
    if (edge > .31f + .74f * clump || (clump < -.36f && rnd() > .14f))
      continue;
    float strike = .63f * clump + .52f * (rnd() - .5f);
    float r = .037f + (.17f + .34f * turnProgress((x - 2.86f) * .47f)) * powf(rnd(), 3.4f);
    r *= .84f + .55f * clump;
    if (r < .14f) {
      Footing foot = {base, normal, tangent, cross(tangent, normal), 1};
      pebble(foot, r, strike, turnProgress((.74f - edge) * .87f), 1.47f);
    } else {
      slab(add(base, mul(normal, -.087f * r)), normal, tangent, r, strike);
    }
  }
  seed = 0x2fb9129u;
  fordGravel();
  flush();
  seed = saved;
}
#include "sills.inc"
static void buildRapids(void) {
  enum {
    rows = STEPS + 1,
    cols = LANES + 1,
    sites = rows * cols + SPILLS * (JET + 1) * (FAN + 1),
    cells = STEPS * LANES + SPILLS * JET * FAN
  };
  _Static_assert(sites < 65536, "Stream mesh indices fit in 16 bits");
  t3_geometry *geo = t3_geometry_new();
  t3_attribute *points = t3_attribute_new(T3_FLOAT32, NULL, sites, 3);
  t3_attribute *flow = t3_attribute_new(T3_FLOAT32, NULL, sites, 4);
  t3_attribute *bed = t3_attribute_new(T3_FLOAT32, NULL, sites, 4);
  t3_attribute *film = t3_attribute_new(T3_FLOAT32, NULL, sites, 2);
  t3_vec2 *veil = film->array;
  t3_attribute *faces = t3_attribute_new(T3_UINT16, NULL, cells * 6, 1);
  P *pos = points->array;
  t3_vec4 *current = flow->array, *bottom = bed->array;
  uint16_t *idx = faces->array;
  int count = 0;
  float travel = 0;
  for (int j = 0; j < rows; ++j) {
    float x = chuteX(j), z = runnel(x), w = fordWidth(x);
    float slope = fordGradient(x);
    if (j)
      travel += (chuteX(j - 1) - x) / runnelSpeed(.5f * (x + chuteX(j - 1)));
    float white = .08f + .45f * turnProgress((slope - .079f) * 1.16f);
    white += .38f / (1 + 5.41f * (x - 1.79f) * (x - 1.79f)) + .32f / (1 + 3.16f * (x - 4.63f) * (x - 4.63f));
    for (int k = 0; k < cols; ++k) {
      int q = j * cols + k;
      float u = 2.22f * k / LANES - 1.11f;
      float meander = tuftField(.97f * x + 17, 3.6f * u) + .39f * tuftField(3.4f * x - u, 6.7f * u);
      float y = fordStage(x), centre = z + u * w, air = 0, occlusion = 0;
      for (int i = 0; i < BLOCKS; ++i) {
        Boulder b = grit[i];
        float r = b.radius;
        float dx = (b.x - x) / r;
        if (dx < -2 || dx > 8)
          continue;
        float dz = fabsf((centre - runnel(b.x) - b.side) / r);
        // A split current leaves a dark meniscus against the exposed rock.
        float edge = dx * dx + dz * dz;
        occlusion = fmaxf(occlusion, turnProgress((1.28f - edge) * .95f));
        float bow = dx + 1.11f - .51f * dz * dz;
        float rise = .23f / (1 + 8 * bow * bow + dz * dz);
        float curl = dz - 1 + .158f * dx;
        air += rise + .67f / (1 + 17 * curl * curl + .34f * dx * dx);
        y += rise * r;
      }
      float head = fminf(1, white + .83f * air + .26f * meander);
      float stream = turnProgress((-x - 1.86f) * .63f);
      y += (head * .064f + .008f) * meander;
      y += stream * fminf(8.41f, fmaxf(0, -x - 2.8f)) * (.017f * u + .036f * tuftField(u * 5.3f, 4.63f));
      P point = waterPoint(x, centre, y);
      pos[q] = point;
      current[q] = (t3_vec4){x, u, travel, head};
      veil[q] = (t3_vec2){0, -occlusion};
      bottom[q] = (t3_vec4){slope, .13f * meander, cloudCover(point) * localLight(point), meander};
      if (j && k)
        waterCell(idx, &count, q, cols);
    }
  }
  spillWater(pos, current, bottom, veil, idx, &count, rows * cols);
  t3_geometry_set_named_attribute(geo, "veil", film);
  t3_release(film);
  t3_geometry_set_attribute(geo, T3_ATTR_POSITION, points);
  t3_geometry_set_named_attribute(geo, "rapids", flow);
  t3_geometry_set_named_attribute(geo, "bottom", bed);
  t3_geometry_set_index(geo, faces);
  t3_release(points);
  t3_release(flow);
  t3_release(bed);
  t3_release(faces);
  t3_material *m = t3_mesh_lambert_material_new(0xffffff);
  m->side = T3_DOUBLE_SIDE;
  m->transparent = true;
  coatGround(m);
  m->depth_write = m->fog = false;
  if (!cw_surface_apply(m, "sbrapid"))
    CW_FATAL("Cannot apply spring water");
  cw_surface_set_texture(m, "sbrapid", "field", soilNoise);
  cw_surface_set(m, "sbrapid", "bank", (float[]){springBank.x, 0, springBank.z}, 3);
  cw_surface_set(m, "sbrapid", "sun", (float[]){day.direction.x, day.direction.y, day.direction.z}, 3);
  cw_surface_set(m, "sbrapid", "beam", (float[]){day.beam.r, day.beam.g, day.beam.b}, 3);
  cw_surface_set(m, "sbrapid", "sky", (float[]){day.sky.r, day.sky.g, day.sky.b}, 3);
  rapids = t3_mesh_new(geo, m);
  rapids->base.render_order = 1;
  t3_object_add((t3_object *)world, rapids);
  t3_release(geo);
  t3_release(m);
  t3_release(rapids);
}
static void wakeAt(const char *key, Pierce mark) {
  P p = waterPoint(mark.x, mark.z, fordStage(mark.x));
  cw_surface_set(rapids->materials[0], "sbrapid", key, (float[]){p.x, p.y, p.z, mark.load}, 4);
}
static void moveRapids(void) {
  if (!rapids)
    return;
  rapids->base.visible = g.s < springStation + 31;
  if (!rapids->base.visible)
    return;
  cw_surface_set_float(rapids->materials[0], "sbrapid", "phase", (g.tick + g.fallTicks + titleTicks) / 60.f);
  castRiders(rapids->materials[0], "sbrapid");
  int i = g.tick % TRAIL_TICKS;
  wakeAt("rear", track[1][i].wheel[0]);
  wakeAt("front", track[1][i].wheel[1]);
  wakeAt("lead", track[0][i].wheel[0]);
}
