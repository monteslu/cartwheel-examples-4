// One material for the track, another for all exposed mountain faces.
// Keep both across changes of route. The tread's fourth component
// measures regrowth at the margin of the track.
static t3_material *trailMaterial, *cragMaterial, *parkMaterial;
#include "wheeltrack.inc"
static t3_texture *soilNoise, *ponds, *ruts;
enum { WET_LINE = 4096 };
static t3_vec4 trailCoord[MAXV];
static t3_material *landMaterial(const char *name, int albedo, t3_texture *field, t3_texture *paths) {
  static const cw_surface_param params[] = {
      {"earth", CW_SURFACE_TEXTURE},  {"sod", CW_SURFACE_TEXTURE},    {"field", CW_SURFACE_TEXTURE},
      {"sun", CW_SURFACE_VEC3},       {"grass", CW_SURFACE_VEC3},     {"haze", CW_SURFACE_VEC4},
      {"focus", CW_SURFACE_FLOAT},    {"wind", CW_SURFACE_FLOAT},     {"axisU", CW_SURFACE_VEC3},
      {"axisV", CW_SURFACE_VEC3},     {"canopy", CW_SURFACE_TEXTURE}, {"grove", CW_SURFACE_VEC4},
      {"moisture", CW_SURFACE_FLOAT}, {"alpine", CW_SURFACE_TEXTURE}, {"contact", CW_SURFACE_VEC4},
      {"roll", CW_SURFACE_VEC4},      {"runoff", CW_SURFACE_VEC3},    {"ponds", CW_SURFACE_TEXTURE},
      {"deck", CW_SURFACE_TEXTURE},   {"gravel", CW_SURFACE_TEXTURE}, {"fringe", CW_SURFACE_TEXTURE},
      {"scree", CW_SURFACE_TEXTURE},  {"ruts", CW_SURFACE_TEXTURE},    {"marks", CW_SURFACE_VEC2}};
  enum { COMMON = 14 };
  static cw_surface_param crown[COMMON + 4];
  if (paths) {
    memcpy(crown, params, COMMON * sizeof *params);
    crown[COMMON] = (cw_surface_param){"paths", CW_SURFACE_TEXTURE};
    crown[COMMON + 1] = (cw_surface_param){"shade", CW_SURFACE_TEXTURE};
    crown[COMMON + 2] = (cw_surface_param){"mapBox", CW_SURFACE_VEC4};
    crown[COMMON + 3] = (cw_surface_param){"air", CW_SURFACE_TEXTURE};
  }
  int count = paths ? COMMON + 4 : albedo == SOIL ? (int)(sizeof params / sizeof params[0]) : COMMON;
  if (!cw_surface_register(
          &(cw_surface_desc){.name = name, .params = paths ? crown : params, .param_count = count}))
    CW_FATAL("Could not register terrain surface");
  t3_material *m = t3_mesh_lambert_material_new(0xffffff);
  m->fog = false;
  m->side = T3_DOUBLE_SIDE;
  if (!cw_surface_apply(m, name))
    CW_FATAL("Could not apply terrain surface");
  cw_surface_set_texture(m, name, "field", field);
  cw_surface_set_texture(m, name, "earth", cw_res_texture(surface[albedo]));
  cw_surface_set_texture(m, name, "sod", cw_res_texture(surface[GRASS]));
  cw_surface_set_texture(m, name, "alpine", cw_res_texture(surface[ALPINE]));
  if (albedo == SOIL) {
    cw_surface_set_texture(m, name, "gravel", cw_res_texture(surface[GRAVEL]));
    cw_surface_set_texture(m, name, "fringe", cw_res_texture(surface[FRINGE]));
    cw_surface_set_texture(m, name, "scree", cw_res_texture(surface[SCREE]));
  }
  if (paths)
    cw_surface_set_texture(m, name, "paths", paths);
  return m;
}
static void makeLand(void) {
  // Each channel has a different random sequence. The shader samples
  // at several scales and directions so features do not line up.
  static uint8_t grain[256 * 256 * 4];
  unsigned saved = seed;
  seed = 0x85ac433b;
  for (unsigned i = 0; i < sizeof grain; ++i)
    grain[i] = (uint8_t)(256 * rnd());
  seed = saved;
  t3_texture *field = t3_data_texture_new(256, 256, grain);
  field->generate_mipmaps = true;
  field->min_filter = T3_LINEAR_MIPMAP_LINEAR;
  // Preserve cross-trail detail along a grazing sightline.
  field->anisotropy = 8;
  cw_res_texture(surface[GRASS])->anisotropy = 12;
  cw_res_texture(surface[SOIL])->anisotropy = 12;
  cw_res_texture(surface[ROCK])->anisotropy = 8;
  field->mag_filter = T3_LINEAR;
  field->wrap_s = field->wrap_t = T3_REPEAT;
  trailMaterial = landMaterial("sbtread", SOIL, field, NULL);
  cragMaterial = landMaterial("sbcrag", ROCK, field, NULL);
  soilNoise = field;
  ponds = t3_data_texture_new(WET_LINE, 1, NULL);
  memset(ponds->pixels, 0, WET_LINE * 4);
  ponds->min_filter = ponds->mag_filter = T3_LINEAR;
  ponds->wrap_s = ponds->wrap_t = T3_CLAMP_TO_EDGE;
  cw_surface_set_texture(trailMaterial, "sbtread", "ponds", ponds);
  cw_surface_set_texture(trailMaterial, "sbtread", "deck", field);
  ruts = t3_data_texture_new(RUT_WINDOW, FIELD, NULL);
  ruts->min_filter = ruts->mag_filter = T3_NEAREST;
  ruts->wrap_s = ruts->wrap_t = T3_CLAMP_TO_EDGE;
  ruts->flip_y = false;
  cw_surface_set_texture(trailMaterial, "sbtread", "ruts", ruts);
}
static void lightLand(const char *name) {
  Tint leaf = route == NARROWS ? (Tint){1.97f, .64f, .25f} : (Tint){.92f, 1.16f, .8f};
  if (route == CROWNLINE)
    leaf = (Tint){.934f, 1.07f, .887f};
  Tint fog = world->fog.color;
  cw_surface_set_global(name, "sun", (float[]){day.direction.x, day.direction.y, day.direction.z}, 3);
  cw_surface_set_global(name, "grass", (float[]){leaf.r, leaf.g, leaf.b}, 3);
  cw_surface_set_global(name, "haze", (float[]){fog.r, fog.g, fog.b, route == CROWNLINE ? .363f : 1}, 4);
}
