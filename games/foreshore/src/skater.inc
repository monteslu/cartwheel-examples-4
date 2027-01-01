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
  if (!asset || asset->len < 16 || memcmp(asset->data, "FS03", 4))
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
static void motion(Rig *r, float tuck, float slide, float steer, int tick, bool won) {
  float weights[POSES] = {0};
  float carve = fminf(1, fabsf(steer));
  float lean = carve * (1 - .52f * tuck) * (1 - slide);
  weights[steer < 0 ? 2 : 3] = lean;
  weights[steer < 0 ? 4 : 5] = slide;
  weights[1] = (1 - lean - slide) * tuck;
  weights[0] = 1 - lean - slide - weights[1];
  if (tick >= 0 && tick < 36 && carve < .14f && slide < .1f) {
    int poses[] = {0, 6, 7, 8, 9, 0};
    float at = tick * 5 / 36.f;
    int k = (int)at;
    float fade = fminf(1, fminf((36 - tick) / 8.f, tick / 5.f));
    for (int i = 0; i < POSES; i++)
      weights[i] *= 1 - fade;
    weights[poses[k]] += (1 - at + k) * fade;
    weights[poses[k + 1]] += (at - k) * fade;
  }
  if (won) {
    memset(weights, 0, sizeof weights);
    weights[10] = 1;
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
      position[i] = add(position[i], mul(PT(p[0], p[1], p[2]), .0001f * weight));
      normal[i].x += v[0] * (weight / 127);
      normal[i].y += v[1] * (weight / 127);
      normal[i].z += v[2] * (weight / 127);
      normal[i].w += (uint8_t)v[3] * (weight / 255);
    }
  }
  r->positions->version++;
  r->normals->version++;
  cw_surface_set(r->finish, "fsboard", "front", contact, 4);
  cw_surface_set(r->finish, "fsboard", "rear", contact + 4, 4);
  cw_surface_set(r->finish, "fsboard", "pressure", contact + 8, 4);
}
// Centre the contact shade on the actual wheels and the lowest point
// on the glove, independently of the board's slip angle.
static void truckShadows(Rig *r, bool blue) {
  const t3_mat4 *basis = &r->body->matrix_world;
  P a = t3_vec3_apply_mat4(PT(0, 0, -.344f), basis);
  P b = t3_vec3_apply_mat4(PT(0, 0, .344f), basis);
  P width = t3_vec3_transform_direction(PT(1, 0, 0), basis);
  P glove = PT(-1200, .032f, 0);
  P *points = r->positions->array;
  if (!r->body->visible || r->paint->transparent)
    a = b = PT(-1200, 0, 0);
  for (int k = 0; !blue && k < r->count; k++)
    if (points[k].y < glove.y)
      glove = points[k];
  P patch = t3_vec3_apply_mat4(glove, basis);
  cw_surface_set(seal, "fsseal", blue ? "blueAxles" : "axles", (float[]){a.x, a.z, b.x, b.z}, 4);
  cw_surface_set(seal, "fsseal", blue ? "blueContact" : "contactPoint",
                 (float[]){patch.x, patch.z, width.x, width.z}, 4);
}
