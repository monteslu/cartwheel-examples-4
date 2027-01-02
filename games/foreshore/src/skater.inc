// Each moving mesh and its caster share exactly the same positions.
// Normals and colours are separate, so a helmet turning into the sun
// catches that light on its shell, its visor and the edge of the glove.
enum { POSES = 11 };
typedef struct {
  t3_object *body, *axle[2], *roller[2][2];
  t3_material *finish;
  t3_mesh *suit;
  t3_material *paint;
  t3_attribute *positions, *normals;
  P puck;
  const uint8_t *poses;
  int count, stride;
} Rig;
static Rig rigs[2];
static cw_res kit;

static t3_object *mount(t3_object *root, float x, float y, float z) {
  t3_object *part = t3_object_new();
  t3_object_add(root, part);
  t3_object_set_position(part, x, y, z);
  t3_release(part);
  return part;
}

static void named(t3_geometry *g, const char *key, const void *data, int count, int size) {
  t3_attribute *a = t3_attribute_new(T3_FLOAT32, data, count, size);
  t3_geometry_set_named_attribute(g, key, a);
  t3_release(a);
}
static void gear(Rig *r, bool local) {
  const cw_blob *asset = cw_res_blob(kit);
  if (!asset || asset->len < 16 || memcmp(asset->data, "FS04", 4))
    CW_FATAL("Missing Foreshore race suit");
  const uint32_t *header = (const uint32_t *)asset->data;
  uint32_t vertices = header[1], indices = header[2], frames = header[3];
  if (!vertices || vertices > MAXV || !indices || indices % 3 || indices > 300000 || frames != POSES ||
      16 + indices * 4 + vertices * 16 + frames * (48 + ((vertices * 10 + 3) & ~3u)) != asset->len)
    CW_FATAL("Invalid Foreshore race suit size");
  const uint32_t *idx = header + 4;
  const P *anchor = (const P *)(idx + indices);
  const uint8_t *swatch = (const uint8_t *)(anchor + vertices);
  r->poses = swatch + 4 * vertices;
  r->stride = 48 + ((vertices * 10 + 3) & ~3u);
  r->count = vertices;
  static t3_vec4 dye[MAXV];
  for (unsigned i = 0; i < vertices; i++) {
    const uint8_t *v = swatch + i * 4;
    dye[i] = (t3_vec4){v[0] * v[0] / 65025.f, v[1] * v[1] / 65025.f, v[2] * v[2] / 65025.f, v[3]};
  }
  static const cw_surface_param params[] = {BEAM_PARAMS,
                                            LAMP_PARAMS,
                                            {"motion", CW_SURFACE_FLOAT},
                                            {"grain", CW_SURFACE_TEXTURE},
                                            {"panorama", CW_SURFACE_TEXTURE},
                                            {"team", CW_SURFACE_VEC4},
                                            {"echo", CW_SURFACE_FLOAT}};
  t3_material *m = r->paint = layer("fsleathers", params, sizeof params / sizeof *params);
  beam("fsleathers", m);
  cw_surface_set_texture(m, "fsleathers", "grain", grain);
  cw_surface_set_texture(m, "fsleathers", "panorama", cw_res_texture(surface[VISTA]));
  cw_surface_set_float(m, "fsleathers", "echo", 0);
  Tint team = t3_color_hex(local ? 0xe6431f : 0x059eca);
  cw_surface_set(m, "fsleathers", "team", (float[]){team.r, team.g, team.b, local ? 0 : 1}, 4);
  t3_geometry *geom = t3_geometry_new();
  t3_attribute *index = t3_attribute_new(T3_UINT32, idx, indices, 1);
  t3_geometry_set_index(geom, index);
  t3_release(index);
  r->positions = t3_attribute_new(T3_FLOAT32, anchor, vertices, 3);
  t3_geometry_set_attribute(geom, T3_ATTR_POSITION, r->positions);
  t3_release(r->positions);
  named(geom, "cut", anchor, vertices, 3);
  named(geom, "dye", dye, vertices, 4);
  named(geom, "facet", dye, vertices, 4);
  r->normals = t3_geometry_get_named_attribute(geom, "facet");
  r->positions->usage = r->normals->usage = T3_DYNAMIC_DRAW;
  r->suit = t3_mesh_new(geom, m);
  r->suit->base.frustum_culled = false;
  t3_object_add(parent, r->suit);
  cast(r->suit);
  t3_release(r->suit);
  t3_release(geom);
  t3_release(m);
}

#include "deck.inc"
static void skater(Rig *r) {
  bool local = r == &rigs[1];
  parent = r->body = mount((t3_object *)world, 0, 0, 0);
  gear(r, local);
  board(r, local);
}
static void motion(Rig *r, float tuck, float slide, float steer, float hand, int tick, float salute,
                   bool blue) {
  // Rider 46 leads with the other foot. Swap the two carving keys and
  // the support hands before reflecting the skeleton. The board still
  // steers into the same turn and the puck stays on the inside.
  float stance = blue ? -1 : 1;
  float weights[POSES] = {0};
  float carve = fminf(1, fabsf(steer));
  float lean = carve * (1 - .52f * tuck) * (1 - slide);
  weights[steer * stance < 0 ? 2 : 3] = lean;
  weights[hand * stance < 0 ? 4 : 5] = slide;
  weights[1] = (1 - lean - slide) * tuck;
  weights[0] = 1 - lean - slide - weights[1];
  if (tick >= 0 && tick < 36) {
    int poses[] = {0, 6, 7, 8, 9, 0};
    float at = tick * 5 / 36.f;
    int k = (int)at;
    float fade = ease((36 - tick) / 9.f) * ease(tick / 6.f);
    fade *= 1 - ease((carve - .111f) / .591f);
    fade *= 1 - ease(slide / .722f);
    for (int i = 0; i < POSES; i++)
      weights[i] *= 1 - fade;
    weights[poses[k]] += (1 - at + k) * fade;
    weights[poses[k + 1]] += (at - k) * fade;
  }
  if (salute > 0) {
    for (int i = 0; i < POSES; i++)
      weights[i] *= 1 - salute;
    weights[10] = salute;
  }
  P *position = r->positions->array;
  t3_vec4 *normal = r->normals->array;
  memset(position, 0, sizeof(P) * r->count);
  memset(normal, 0, sizeof *normal * r->count);
  float contact[12] = {0};
  for (int frame = 0; frame < POSES; frame++) {
    float weight = weights[frame];
    if (weight <= .00001f)
      continue;
    const float *sole = (const float *)(r->poses + frame * r->stride);
    for (int k = 0; k < 12; k++)
      contact[k] += sole[k] * weight;
    const int16_t *p = (const int16_t *)(sole + 12);
    const int8_t *v = (const int8_t *)(p + 3 * r->count);
    for (int i = 0; i < r->count; i++, p += 3, v += 4) {
      position[i] = add(position[i], mul(PT(p[0] * stance, p[1], p[2]), .0001f * weight));
      normal[i].x += v[0] * stance * (weight / 127);
      normal[i].y += v[1] * (weight / 127);
      normal[i].z += v[2] * (weight / 127);
      normal[i].w += (uint8_t)v[3] * (weight / 255);
    }
  }
  r->positions->version++;
  r->normals->version++;
  for (int k = 0; k < 8; k += 2)
    contact[k] *= stance;
  cw_surface_set(r->finish, "fsboard", "front", contact, 4);
  cw_surface_set(r->finish, "fsboard", "rear", contact + 4, 4);
  cw_surface_set(r->finish, "fsboard", "pressure", contact + 8, 4);
}
