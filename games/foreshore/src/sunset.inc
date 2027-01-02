// The panorama's sun is 34 degrees east of north and five degrees
// above the horizon. Keep the shadow, rim light and sea aligned with it.
#include "cartwheel/surface.h"
#include "cartwheel/core.h"
static t3_material *foliage, *grove, *dapple, *steel;
static t3_material *sea, *seal, *silhouette, *terrainPaint, *carPaint, *carWindow;
static t3_render_target *surround, *flank, *reflection;
static t3_camera *mirrorEye, *helmetEye;
static t3_render_target *shieldView;
static t3_scene *marina;
static t3_camera *oncoming;
static t3_render_target *depths;
static t3_camera *solar;
static t3_scene *casters;
static t3_scene *distantCasters;
static t3_camera *distantSun;
static t3_render_target *skyline;
static t3_material *distantFoliage, *distantSolid;
static t3_texture *grain, *tracks, *packFilm;
enum { MARK_W = 640, MARK_H = 512, PAD_W = 160, PACK_W = MARK_W + PAD_W };
static t3_texture *newTracks(int width);
static P sun, across, below;
typedef struct {
  t3_mesh *mesh, *shade, *distant;
} Projection;
// A dense stretch of forest can exceed one vertex batch many times.
// Store one entry per actual batch for shadows and harbour reflections,
// including the high pass when it is loaded later in a session.
typedef struct {
  Projection *items;
  int count, capacity;
} Projections;
static Projections projections;
static void addProjection(Projections *list, Projection record) {
  if (list->count == list->capacity) {
    list->capacity = list->capacity ? list->capacity * 2 : 128;
    list->items = cw_realloc(list->items, sizeof *list->items * list->capacity, CW_MEM_GAME);
  }
  list->items[list->count++] = record;
}
static void clearProjections(Projections *list) {
  cw_free(list->items);
  *list = (Projections){0};
}

static t3_material *layer(const char *name, const cw_surface_param *params, int count) {
  bool sways = !strcmp(name, "fsfrond") || !strcmp(name, "fsdapple");
  if (!cw_surface_register(
          &(cw_surface_desc){.name = name, .params = params, .param_count = count, .moves_vertices = sways}))
    CW_FATAL("Cannot register Foreshore surface");
  t3_material *m = t3_mesh_lambert_material_new(0xffffff);
  m->side = T3_DOUBLE_SIDE;
  m->fog = false;
  if (!cw_surface_apply(m, name))
    CW_FATAL("Cannot apply Foreshore surface");
  return m;
}
static void direction(const char *name, const char *key, P v) {
  cw_surface_set_global(name, key, (float[]){v.x, v.y, v.z}, 3);
}
static void beam(const char *name, t3_material *material) {
  direction(name, "sun", sun);
  direction(name, "crossU", mul(across, 1.f / 27));
  direction(name, "crossV", mul(below, 1.f / 12));
  cw_surface_set_texture(material, name, "depths", depths->texture);
  cw_surface_set_texture(material, name, "skyline", skyline->texture);
}
#define LAMP_PARAMS                                                                                          \
  {"bulb", CW_SURFACE_VEC4}, {"forward", CW_SURFACE_VEC3}, { "lateral", CW_SURFACE_VEC3 }
#define PORT_PARAMS                                                                                          \
  {"sun", CW_SURFACE_VEC3}, {"lightAt", CW_SURFACE_VEC3}, {"crossU", CW_SURFACE_VEC3},                       \
      {"crossV", CW_SURFACE_VEC3}, {"depths", CW_SURFACE_TEXTURE}, {                                         \
    "squall", CW_SURFACE_VEC2                                                                                \
  }
#define BEAM_PARAMS                                                                                          \
  PORT_PARAMS, { "skyline", CW_SURFACE_TEXTURE }
// Both volumes share a centre and the same geometry. This material
// encodes depth over the full 320 m of the wider sun camera.
static t3_material *distantShade(const char *name) {
  t3_material *m = t3_mesh_lambert_material_new(0xffffff);
  m->side = T3_DOUBLE_SIDE;
  m->fog = false;
  if (!cw_surface_apply(m, name))
    CW_FATAL("Foreshore wide shadow unavailable");
  P light = mul(sun, 96.f / 320);
  cw_surface_set(m, name, "sun", (float[]){light.x, light.y, light.z}, 3);
  return m;
}
static void sunset(void) {
  sun = unit(PT(.555f, .08f, -.83f));
  across = unit(cross(PT(0, 1, 0), sun));
  below = cross(across, sun);
  casters = t3_scene_new();
  solar = t3_orthographic_camera_new(-13.5f, 13.5f, 6, -6, .01f, 96);
  t3_render_target_options options = t3_render_target_options_default();
  depths = t3_render_target_new(3072, 1536, &options);
  distantCasters = t3_scene_new();
  distantSun = t3_orthographic_camera_new(-67.5f, 67.5f, 30, -30, .01f, 320);
  skyline = t3_render_target_new(3072, 1536, &options);
  static const cw_surface_param shadowParams[] = {{"sun", CW_SURFACE_VEC3}, {"lightAt", CW_SURFACE_VEC3}};
  silhouette = layer("fsshadow", shadowParams, 2);
  direction("fsshadow", "sun", sun);

  static uint8_t texels[256 * 256 * 4];
  seed = 0x8d2657a1;
  for (unsigned i = 0; i < sizeof texels; i++)
    texels[i] = (uint8_t)(rnd() * 256);
  grain = t3_data_texture_new(256, 256, texels);
  grain->generate_mipmaps = true;
  grain->min_filter = T3_LINEAR_MIPMAP_LINEAR;
  grain->mag_filter = T3_LINEAR;
  grain->wrap_s = grain->wrap_t = T3_REPEAT;
  static const cw_surface_param skyParams[] = {
      {"panorama", CW_SURFACE_TEXTURE}, {"grain", CW_SURFACE_TEXTURE},      {"sun", CW_SURFACE_VEC3},
      {"seconds", CW_SURFACE_FLOAT},    {"reflection", CW_SURFACE_TEXTURE}, {"horizon", CW_SURFACE_VEC2},
      {"packet", CW_SURFACE_VEC2},      {"launch", CW_SURFACE_VEC4},        {"squall", CW_SURFACE_VEC2},
      {"chart", CW_SURFACE_TEXTURE}};
  t3_render_target_options wave = t3_render_target_options_default();
  wave.type = T3_HALF_FLOAT_TYPE;
  reflection = t3_render_target_new(1024, 512, &wave);
  marina = t3_scene_new();
  marina->fog = t3_fog_linear(0x915f66, 23, 481);
  mirrorEye = t3_perspective_camera_new(74, 2, .38f, 6200);
  sea = layer("fscoast", skyParams, sizeof skyParams / sizeof *skyParams);
  cw_surface_set_texture(sea, "fscoast", "reflection", reflection->texture);
  cw_surface_set_texture(sea, "fscoast", "panorama", cw_res_texture(surface[VISTA]));
  cw_surface_set_texture(sea, "fscoast", "grain", grain);
  chart();
  cw_surface_set_texture(sea, "fscoast", "chart", soundings);
  direction("fscoast", "sun", sun);
  static const cw_surface_param roadParams[] = {{"aggregate", CW_SURFACE_TEXTURE},
                                                {"grain", CW_SURFACE_TEXTURE},
                                                BEAM_PARAMS,
                                                LAMP_PARAMS,
                                                {"frontTyres", CW_SURFACE_VEC4},
                                                {"rearTyres", CW_SURFACE_VEC4},
                                                {"racer", CW_SURFACE_VEC4},
                                                {"rival", CW_SURFACE_VEC4},
                                                {"frontPair", CW_SURFACE_VEC4},
                                                {"backPair", CW_SURFACE_VEC4},
                                                {"palms", CW_SURFACE_VEC4},
                                                {"blueFront", CW_SURFACE_VEC4},
                                                {"blueRear", CW_SURFACE_VEC4},
                                                {"tracks", CW_SURFACE_TEXTURE},
                                                {"packFilm", CW_SURFACE_TEXTURE},
                                                {"gold", CW_SURFACE_VEC4},
                                                {"violet", CW_SURFACE_VEC4},
                                                {"mint", CW_SURFACE_VEC4},
                                                {"echo", CW_SURFACE_VEC4},
                                                {"puddleEye", CW_SURFACE_VEC4},
                                                {"puddleR", CW_SURFACE_VEC3},
                                                {"puddleU", CW_SURFACE_VEC3},
                                                {"puddleF", CW_SURFACE_VEC3},
                                                {"puddle", CW_SURFACE_TEXTURE}};
  _Static_assert(sizeof roadParams / sizeof *roadParams <= 32,
                 "Road exceeds the cart surface parameter limit");
  seal = layer("fsseal", roadParams, sizeof roadParams / sizeof *roadParams);
  cw_res_texture(surface[ROAD])->anisotropy = 12;
  cw_surface_set_texture(seal, "fsseal", "aggregate", cw_res_texture(surface[ROAD]));
  cw_surface_set_texture(seal, "fsseal", "grain", grain);
  cw_surface_set_texture(seal, "fsseal", "puddle", grain);
  tracks = newTracks(MARK_W);
  packFilm = newTracks(PACK_W);
  cw_surface_set_texture(seal, "fsseal", "tracks", tracks);
  cw_surface_set_texture(seal, "fsseal", "packFilm", packFilm);
  beam("fsseal", seal);
  static const cw_surface_param railParams[] = {{"grain", CW_SURFACE_TEXTURE}, BEAM_PARAMS, LAMP_PARAMS};
  steel = layer("fszinc", railParams, sizeof railParams / sizeof *railParams);
  cw_surface_set_texture(steel, "fszinc", "grain", grain);
  beam("fszinc", steel);
  static const cw_surface_param bankParams[] = {
      {"moss", CW_SURFACE_TEXTURE}, {"rock", CW_SURFACE_TEXTURE}, {"grain", CW_SURFACE_TEXTURE}, BEAM_PARAMS};
  terrainPaint = layer("fsbank", bankParams, sizeof bankParams / sizeof *bankParams);
  cw_res_texture(surface[GRASS])->anisotropy = 8;
  cw_res_texture(surface[ROCK])->anisotropy = 12;
  cw_surface_set_texture(terrainPaint, "fsbank", "moss", cw_res_texture(surface[GRASS]));
  cw_surface_set_texture(terrainPaint, "fsbank", "rock", cw_res_texture(surface[ROCK]));
  cw_surface_set_texture(terrainPaint, "fsbank", "grain", grain);
  beam("fsbank", terrainPaint);
  static const cw_surface_param frondParams[] = {
      {"atlas", CW_SURFACE_TEXTURE}, {"grain", CW_SURFACE_TEXTURE}, BEAM_PARAMS, {"haze", CW_SURFACE_FLOAT}};
  foliage = layer("fsfrond", frondParams, sizeof frondParams / sizeof *frondParams);
  cw_res_texture(surface[FLORA])->anisotropy = 8;
  grove = t3_mesh_lambert_material_new(0xffffff);
  grove->side = T3_DOUBLE_SIDE;
  grove->fog = false;
  if (!cw_surface_apply(grove, "fsfrond"))
    CW_FATAL("Cannot apply harbour grove material");
  for (int i = 0; i < 2; i++) {
    t3_material *trees = i ? grove : foliage;
    cw_surface_set_texture(trees, "fsfrond", "atlas", cw_res_texture(surface[FLORA]));
    cw_surface_set_texture(trees, "fsfrond", "grain", grain);
    cw_surface_set_float(trees, "fsfrond", "haze", 1);
    beam("fsfrond", trees);
  }
  static const cw_surface_param leafParams[] = {{"atlas", CW_SURFACE_TEXTURE},
                                                {"grain", CW_SURFACE_TEXTURE},
                                                {"sun", CW_SURFACE_VEC3},
                                                {"lightAt", CW_SURFACE_VEC3},
                                                {"squall", CW_SURFACE_VEC2}};
  dapple = layer("fsdapple", leafParams, sizeof leafParams / sizeof *leafParams);
  cw_surface_set_texture(dapple, "fsdapple", "atlas", cw_res_texture(surface[FLORA]));
  direction("fsdapple", "sun", sun);
  distantFoliage = distantShade("fsdapple");
  distantSolid = distantShade("fsshadow");
  cw_surface_set_texture(distantFoliage, "fsdapple", "atlas", cw_res_texture(surface[FLORA]));
  cw_surface_set_global_texture("fsdapple", "grain", grain);
  static const cw_surface_param carParams[] = {BEAM_PARAMS,
                                               {"panorama", CW_SURFACE_TEXTURE},
                                               {"grain", CW_SURFACE_TEXTURE},
                                               {"surround", CW_SURFACE_TEXTURE},
                                               {"flank", CW_SURFACE_TEXTURE},
                                               {"probeEye", CW_SURFACE_VEC4},
                                               {"closing", CW_SURFACE_FLOAT}};
  carPaint = layer("fstraffic", carParams, sizeof carParams / sizeof *carParams);
  carWindow = t3_mesh_lambert_material_new(0xffffff);
  carWindow->side = T3_DOUBLE_SIDE;
  carWindow->transparent = true;
  carWindow->fog = false;
  carWindow->depth_write = false;
  if (!cw_surface_apply(carWindow, "fstraffic"))
    CW_FATAL("Foreshore glazing material unavailable");
  t3_render_target_options reflective = t3_render_target_options_default();
  reflective.type = T3_HALF_FLOAT_TYPE;
  shieldView = t3_render_target_new(768, 432, &reflective);
  helmetEye = t3_perspective_camera_new(110, 16.f / 9, .054f, 8500);
  surround = t3_render_target_new(768, 480, &reflective);
  flank = t3_render_target_new(768, 480, &reflective);
  oncoming = t3_perspective_camera_new(118, 1.6f, .085f, 8500);
  for (int j = 0; j < 2; j++) {
    t3_material *piece = j ? carPaint : carWindow;
    cw_surface_set_texture(piece, "fstraffic", "panorama", cw_res_texture(surface[VISTA]));
    cw_surface_set_texture(piece, "fstraffic", "grain", grain);
    cw_surface_set_texture(piece, "fstraffic", "surround", surround->texture);
    cw_surface_set_texture(piece, "fstraffic", "flank", flank->texture);
    beam("fstraffic", piece);
  }
}
static void cast(t3_mesh *mesh) {
  t3_mesh *shade = t3_mesh_new(mesh->geometry, mesh->materials[0] == foliage ? dapple : silhouette);
  t3_object_add((t3_object *)casters, shade);
  t3_release(shade);
  t3_mesh *wide = t3_mesh_new(mesh->geometry, mesh->materials[0] == foliage ? distantFoliage : distantSolid);
  t3_object_add((t3_object *)distantCasters, wide);
  t3_release(wide);
  addProjection(&projections, (Projection){mesh, shade, wide});
}
static void footprint(const char *name, float x, float s, float yaw) {
  cw_surface_set(seal, "fsseal", name, (float[]){x, s, cosf(yaw), sinf(yaw)}, 4);
}
static void projectSun(P origin) {
  // Snap to texel centres to stabilise the grid as the rider crosses
  // the whole kilometre, especially along the narrow edge of a rail.
  float u = dot(origin, across) * 3072 / 135.f, v = dot(origin, below) * 1536 / 60.f;
  origin =
      add(origin, add(mul(across, (roundf(u) - u) * 135 / 3072), mul(below, (roundf(v) - v) * 60 / 1536)));
  direction("fsseal", "lightAt", origin);
  direction("fszinc", "lightAt", origin);
  direction("fsboard", "lightAt", origin);
  direction("fsbank", "lightAt", origin);
  direction("fsfrond", "lightAt", origin);
  direction("fsdapple", "lightAt", origin);
  direction("fstraffic", "lightAt", origin);
  direction("fsleathers", "lightAt", origin);
  direction("fsdrizzle", "lightAt", origin);
  direction("fssilk", "lightAt", origin);
  direction("fsshadow", "lightAt", origin);
  t3_object_update_matrix_world(world, false);
  for (int i = 0; i < projections.count; ++i) {
    Projection pair = projections.items[i];
    pair.shade->base.visible = !pair.mesh->materials[0]->transparent;
    for (const t3_object *o = &pair.mesh->base; o && pair.shade->base.visible; o = o->parent)
      pair.shade->base.visible = o->visible;
    pair.distant->base.visible = pair.shade->base.visible;
    if (pair.shade->base.visible) {
      t3_object_set_matrix_world(pair.shade, &pair.mesh->base.matrix_world);
      t3_object_set_matrix_world(pair.distant, &pair.mesh->base.matrix_world);
    }
  }
  P source = add(origin, mul(sun, 48));
  solar->base.up = mul(below, -1);
  t3_object_set_position(solar, source.x, source.y, source.z);
  t3_object_look_at(solar, origin.x, origin.y, origin.z);
  t3_renderer_set_clear_color(render, 0, 0);
  t3_renderer_set_render_target(render, depths);
  t3_renderer_render(render, casters, solar);
  source = add(origin, mul(sun, 160));
  distantSun->base.up = solar->base.up;
  t3_object_set_position(distantSun, source.x, source.y, source.z);
  t3_object_look_at(distantSun, origin.x, origin.y, origin.z);
  t3_renderer_set_render_target(render, skyline);
  t3_renderer_render(render, distantCasters, distantSun);
  t3_renderer_set_render_target(render, NULL);
}
static void clearSunset(void) {
  cw_surface_remove(distantFoliage, "fsdapple");
  cw_surface_remove(distantSolid, "fsshadow");
  t3_release(distantCasters);
  t3_release(distantFoliage);
  t3_release(distantSolid);
  t3_release(distantSun);
  t3_release(skyline);
  cw_surface_remove(steel, "fszinc");
  t3_release(steel);
  cw_surface_remove(seal, "fsseal");
  cw_surface_remove(sea, "fscoast");
  cw_surface_remove(silhouette, "fsshadow");
  cw_surface_remove(foliage, "fsfrond");
  cw_surface_remove(grove, "fsfrond");
  t3_release(grove);
  cw_surface_remove(dapple, "fsdapple");
  t3_release(foliage);
  t3_release(dapple);
  cw_surface_remove(terrainPaint, "fsbank");
  t3_release(terrainPaint);
  cw_surface_remove(carPaint, "fstraffic");
  t3_release(carPaint);
  cw_surface_remove(carWindow, "fstraffic");
  t3_release(carWindow);
  t3_release(shieldView);
  t3_release(helmetEye);
  t3_release(surround);
  t3_release(flank);
  t3_release(marina);
  t3_release(mirrorEye);
  t3_release(reflection);
  t3_release(oncoming);
  t3_release(casters);
  t3_release(seal);
  t3_release(sea);
  t3_release(silhouette);
  t3_release(grain);
  t3_release(soundings);
  t3_release(tracks);
  tracks = NULL;
  t3_release(packFilm);
  packFilm = NULL;
  t3_release(depths);
  t3_release(solar);
  clearProjections(&projections);
}
