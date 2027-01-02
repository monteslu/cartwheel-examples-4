// Wind and cast shadows are sampled on the GPU across the entire strip.
// Only stems under passing tyres need new positions from the simulation.
enum { TUSSOCK, FESCUE, GRASSES };
static const char *bladeName[GRASSES] = {"sbblade", "sbgrass"};
static const char *leafDepth[GRASSES] = {"sbcanopy", "sbgrassz"};
static t3_material *blades[GRASSES];

static t3_material *grassSurface(const char *name, const cw_surface_param *params, int count) {
  if (!cw_surface_register(&(cw_surface_desc){
          .name = name, .params = params, .param_count = count, .moves_vertices = true}))
    CW_FATAL("Could not register grass surface");
  t3_material *m = t3_mesh_lambert_material_new(0xffffff);
  m->side = T3_DOUBLE_SIDE;
  m->fog = false;
  if (!cw_surface_apply(m, name))
    CW_FATAL("Could not apply grass surface");
  return m;
}
#include "canopy.inc"
static float bend[MAXV];
static uint8_t bladeEdge[MAXV];
// Two sign bits describe the left cut, right cut and tip. Shared points
// on a folded leaf carry the same value through both triangles.
static void leafEdges(bool folded) {
  static const uint8_t ribbon[] = {1, 2, 1, 1, 2, 2, 2, 1, 3};
  static const uint8_t shoot[] = {1, 2, 3};
  if (folded)
    memcpy(bladeEdge + n - 9, ribbon, sizeof ribbon);
  else
    memcpy(bladeEdge + n - 3, shoot, sizeof shoot);
}
static void makeBlades(void) {
  static const cw_surface_param params[] = {
      {"sun", CW_SURFACE_VEC3},       {"wind", CW_SURFACE_FLOAT},   {"focus", CW_SURFACE_FLOAT},
      {"axisU", CW_SURFACE_VEC3},     {"axisV", CW_SURFACE_VEC3},   {"player", CW_SURFACE_VEC4},
      {"other", CW_SURFACE_VEC4},     {"bike", CW_SURFACE_TEXTURE}, {"rival", CW_SURFACE_TEXTURE},
      {"third", CW_SURFACE_VEC4},     {"fourth", CW_SURFACE_VEC4},  {"aqua", CW_SURFACE_TEXTURE},
      {"gold", CW_SURFACE_TEXTURE},   {"toe", CW_SURFACE_VEC4},     {"heel", CW_SURFACE_VEC4},
      {"canopy", CW_SURFACE_TEXTURE}, {"grove", CW_SURFACE_VEC4},   {"moisture", CW_SURFACE_FLOAT},
      {"grain", CW_SURFACE_TEXTURE}};
  for (int i = 0; i < GRASSES; ++i)
    blades[i] = grassSurface(bladeName[i], params, sizeof params / sizeof params[0] - (i != TUSSOCK));
  if (!cw_surface_set_texture(blades[TUSSOCK], bladeName[TUSSOCK], "grain", soilNoise))
    CW_FATAL("Missing Skybreak wood grain");
}
static t3_mesh *rapids;
static void bindRiders(t3_material *m, const char *name) {
  const char *textures[FIELD] = {"rival", "bike", "aqua", "gold"};
  for (int j = 0; j < FIELD; j++)
    cw_surface_set_texture(m, name, textures[j], rigs[j < riderCount ? j : 0].shadow->materials[0]->map);
}
static void bindSilhouettes(void) {
  for (int i = 0; i < GRASSES; ++i)
    bindRiders(blades[i], bladeName[i]);
  if (rapids)
    bindRiders(rapids->materials[0], "sbrapid");
}
static void castRiders(t3_material *m, const char *name) {
  cw_surface_set(m, name, "axisU", (float[]){shadowX.x, shadowX.y, shadowX.z}, 3);
  cw_surface_set(m, name, "axisV", (float[]){shadowY.x, shadowY.y, shadowY.z}, 3);
  const char *origins[FIELD] = {"other", "player", "third", "fourth"};
  for (int j = 0; j < FIELD; j++) {
    if (j >= riderCount) {
      cw_surface_set(m, name, origins[j], (float[]){0, 0, 0, 0}, 4);
      continue;
    }
    t3_mesh *mesh = rigs[j].shadow;
    P p = rigs[j].body->position;
    float visibility = mesh->base.visible ? mesh->materials[0]->opacity : 0;
    cw_surface_set(m, name, origins[j], (float[]){p.x, p.y, p.z, visibility}, 4);
  }
}
static void shadeMeadow(void) {
  float seconds = windSeconds();
  if (route == CROWNLINE)
    cw_surface_set_float(citySky, "sbsky", "wind", seconds);
  cw_surface_set_float(condensation, "sbmist", "wind", seconds);
  cw_surface_set_float(trailMaterial, "sbtread", "wind", seconds);
  cw_surface_set_float(cragMaterial, "sbcrag", "wind", seconds);
  if (parkMaterial)
    cw_surface_set_float(parkMaterial, "sbcrown", "wind", seconds);
  // The shadow map supplies a hard solar silhouette. The tyres and
  // rider also occlude the sky even when a cloud covers the sun.
  // Follow the sprung frame and front fork, including a manual.
  P heel = add(player->position, t3_vec3_apply_quat(PT(0, 0, .433f), player->quaternion));
  P toe = add(player->position, t3_vec3_apply_quat(PT(0, g.compression, -.799f), player->quaternion));
  float pressure = g.fallTicks ? 0 : 1 - turnProgress(g.height / .54f);
  float front = pressure * (1 - turnProgress(g.frontLift / .31f));
  for (int i = 0; i < GRASSES; ++i) {
    cw_surface_set_float(blades[i], bladeName[i], "wind", seconds);
    castRiders(blades[i], bladeName[i]);
    cw_surface_set(blades[i], bladeName[i], "heel", (float[]){heel.x, heel.y, heel.z, pressure}, 4);
    cw_surface_set(blades[i], bladeName[i], "toe", (float[]){toe.x, toe.y, toe.z, front}, 4);
  }
}
static void leaf(P a, Tint c, float flex) {
  vertex(a, c, 0, 0);
  bend[n - 1] = fminf(flex, 3582.f / 2048);
}
// Code 3583 marks loose shale. Reserve 3584 through 4095 for bark. Rigid
// roots can carry a 32 by 16 grid instead of a wind displacement.
static void rootVertex(P p, Tint c, int segment, int rib) {
  vertex(p, c, 0, 0);
  bend[n - 1] = (3584 + 16 * segment + rib) / 2048.f;
}
// Use the exact integer range of two float attributes for four 12-bit
// channels. Square-root coding preserves detail in the shaded roots and
// still carries linear highlights up to 9. Decode before interpolation.
static float grassValue(float x) { return roundf(fminf(4095, 1365 * sqrtf(fmaxf(0, x)))); }
static t3_vec2 packSprig(Tint c, float bendMetres) {
  float flex = roundf(fminf(4095, fmaxf(0, bendMetres * 2048)));
  return (t3_vec2){4096 * grassValue(c.r) + grassValue(c.g), 4096 * grassValue(c.b) + flex};
}
static void storeMeadow(t3_mesh **mesh, int capacity) {
  if (n > capacity)
    CW_FATAL("Grass patch exceeds its vertex buffer");
  if (!*mesh) {
    t3_geometry *geo = t3_geometry_new();
    t3_attribute *pos = t3_attribute_new(T3_FLOAT32, NULL, capacity, 3);
    t3_attribute *tint = t3_attribute_new(T3_FLOAT32, NULL, capacity, 2);
    pos->usage = tint->usage = T3_DYNAMIC_DRAW;
    t3_geometry_set_attribute(geo, T3_ATTR_POSITION, pos);
    t3_geometry_set_named_attribute(geo, "plume", tint);
    *mesh = t3_mesh_new(geo, blades[TUSSOCK]);
    registerLeaves(*mesh);
    (*mesh)->base.frustum_culled = false;
    t3_object_add((t3_object *)world, *mesh);
    t3_release(*mesh);
    t3_release(pos);
    t3_release(tint);
    t3_release(geo);
  }
  (*mesh)->base.visible = n > 0;
  t3_geometry *geo = (*mesh)->geometry;
  geo->draw_count = n;
  t3_attribute *pos = geo->attributes[T3_ATTR_POSITION];
  t3_attribute *tint = t3_geometry_get_named_attribute(geo, "plume");
  memcpy(pos->array, xyz, n * sizeof *xyz);
  t3_vec2 *plumes = tint->array;
  for (int k = 0; k < n; ++k) {
    t3_vec2 p = packSprig(rgb[k], bend[k]);
    plumes[k] = (t3_vec2){bladeEdge[k] & 1 ? -fmaxf(1, p.x) : p.x, bladeEdge[k] & 2 ? -fmaxf(1, p.y) : p.y};
  }
  memset(bend, 0, n * sizeof *bend);
  memset(bladeEdge, 0, n);
  if (n) {
    t3_attribute_add_update_range(pos, 0, n);
    t3_attribute_add_update_range(tint, 0, n);
    pos->version++;
    tint->version++;
  }
  n = 0;
}
