// Pack the four pedal cycles once. Texel zero carries the high bytes,
// texel one the low bytes and texel two the signed normal. A shared
// texture fits both riders and their fitted pads at all 96 pedal samples.
enum {
  POSE_WIDTH = 1024,
  POSE_ROWS = 23,
  POSE_STRIDE = POSE_WIDTH * 3,
  POSE_HEIGHT = PEDAL_FRAMES * POSE_ROWS
};
static t3_texture *poses, *enamel;
static t3_camera *sunLens;
static t3_mesh *tread;
static unsigned treadSource[MAXV];
static float dustWear[MAXV];

static void registerKit(void) {
  static const cw_surface_param params[] = {
      {"sun", CW_SURFACE_VEC3},      {"origin", CW_SURFACE_VEC3},    {"sky", CW_SURFACE_VEC3},
      {"beam", CW_SURFACE_VEC3},     {"crossU", CW_SURFACE_VEC3},    {"crossV", CW_SURFACE_VEC3},
      {"finish", CW_SURFACE_VEC4},   {"colour", CW_SURFACE_TEXTURE}, {"depth", CW_SURFACE_TEXTURE},
      {"poses", CW_SURFACE_TEXTURE}, {"pedal", CW_SURFACE_VEC4},     {"neck", CW_SURFACE_VEC3},
      {"lean", CW_SURFACE_VEC4},     {"grain", CW_SURFACE_TEXTURE},  {"horizon", CW_SURFACE_TEXTURE},
      {"jersey", CW_SURFACE_FLOAT},  {"lacquer", CW_SURFACE_FLOAT},  {"clay", CW_SURFACE_FLOAT},
      {"disc", CW_SURFACE_FLOAT}};
  const char *names[] = {"sbrider", "sbgear", "sbform", "sbsolid"};
  for (int i = 0; i < 4; ++i)
    if (!cw_surface_register(&(cw_surface_desc){.name = names[i],
                                                .params = params,
                                                .param_count = sizeof params / sizeof params[0],
                                                .moves_vertices = !(i % 2)}))
      CW_FATAL("Cannot register the rider surfaces");
  uint8_t white[4] = {255, 255, 255, 255};
  enamel = t3_data_texture_new(1, 1, white);
  enamel->wrap_s = enamel->wrap_t = T3_REPEAT;
  enamel->mag_filter = enamel->min_filter = T3_LINEAR;
  float extent = .5f / .22f;
  sunLens = t3_orthographic_camera_new(-extent, extent, extent, -extent, .01f, 9);
}

static void storePoses(Rig *rig) {
  if (poses)
    return;
  uint8_t *data = calloc(POSE_STRIDE * POSE_HEIGHT, 4);
  if (!data)
    CW_FATAL("Skybreak pose storage exhausted");
  for (int i = 0; i < rig->count; ++i) {
    Motion *m = &rig->parts[i];
    if (m->poseCount == 1)
      continue;
    if (m->first + m->vertices > POSE_WIDTH * POSE_ROWS)
      CW_FATAL("Too many moving vertices in Skybreak rider");
    for (unsigned j = 0; j < m->poseCount; ++j) {
      const int16_t *p = (const int16_t *)(m->poses + j * m->stride);
      const int8_t *normal = (const int8_t *)(p + m->vertices * 3);
      uint8_t *q = data + 12 * (j * POSE_WIDTH * POSE_ROWS + m->first);
      for (unsigned k = 0; k < m->vertices; k++, q += 12) {
        for (int axis = 0; axis < 3; ++axis) {
          unsigned n = *p++ + 32768;
          q[axis] = n >> 8;
          q[4 + axis] = n & 255;
          q[8 + axis] = *normal++ + 128;
        }
        q[3] = q[7] = q[11] = 255;
      }
    }
  }
  poses = t3_data_texture_new(POSE_STRIDE, POSE_HEIGHT, data);
  poses->min_filter = poses->mag_filter = T3_NEAREST;
  poses->flip_y = false;
  free(data);
}

static const char *riderProgram(bool moving, bool shadow) {
  return shadow ? (moving ? "sbform" : "sbsolid") : (moving ? "sbrider" : "sbgear");
}

static void named(t3_geometry *geo, const char *name, const void *data, int count, int stride) {
  t3_attribute *a = t3_attribute_new(T3_FLOAT32, data, count, stride);
  t3_geometry_set_named_attribute(geo, name, a);
  t3_release(a);
}

static t3_material *riderMaterial(bool moving, bool shadow) {
  t3_material *m = t3_mesh_lambert_material_new(0xffffff);
  m->side = T3_DOUBLE_SIDE;
  m->fog = false;
  if (!cw_surface_apply(m, riderProgram(moving, shadow)))
    CW_FATAL("Cannot apply Skybreak rider material");
  return m;
}

static void shadeKit(Rig *rig, int part, bool tyre) {
  Motion *m = &rig->parts[part];
  bool moving = m->poseCount > 1;
  bool spokes = part == 5 || part == 7;
  const char *name = riderProgram(moving, false);
  t3_mesh *mesh = tyre ? tread : m->mesh;
  t3_geometry *geo = mesh->geometry;
  int count = geo->attributes[T3_ATTR_POSITION]->count;
  t3_material *mat = mesh->materials[0];
  const int8_t *normals = (const int8_t *)(m->poses + 6 * m->vertices);
  static float layer[MAXV];
  // The dye maps carry the colour of the unlit cloth. Calibrate each
  // swatch for its diffuse reflectance under the same mountain sun.
  // Leave the baked folds and the painted numerals in that light too.
  float fabric = rig == &rigs[1] ? .76f : rig == &rigs[0] ? .335f : .371f;
  float scale = (spokes ? .32f : part == 1 ? fabric : part == 13 ? .66f : part == 2 ? .69f : .84f) / 156.f;
  for (int i = 0; i < count; ++i) {
    unsigned v = tyre ? treadSource[i] : (unsigned)i;
    const uint8_t *c = m->base + 3 * v;
    layer[i] = tyre ? dustWear[i] : m->cloth ? m->cloth[v] : 0;
    rgb[i] = (Tint){c[0] * scale, c[1] * scale, c[2] * scale};
    // Retain the shell's baked occlusion and change the copper
    // inlays separately from the carbon and the mirrored goggle lens.
    if (part == 13 || part == 14) {
      float stripe = rgb[i].r;
      if (part == 13 && rig == &rigs[0]) {
        // A red lacquered crown and chalk trim let us distinguish the
        // two racers from above. Preserve the moulded vent shadows.
        layer[i] = -3;
        if (c[0] > 2 * c[1])
          rgb[i] = (Tint){.82f * stripe, .75f * stripe, .61f * stripe};
        else if (c[0] > 25 && c[0] >= c[1])
          rgb[i] = (Tint){1.09f * stripe, .027f * stripe, .034f * stripe};
      } else if (part == 13 && rig == &rigs[1]) {
        // Isolate the copper piping and chalk crown. Leave the carbon
        // vents, inner liner and elastic untouched by race finishes.
        if (c[0] > 2 * c[1])
          layer[i] = .35f;
        else if (c[0] > 25 && c[0] >= c[1])
          layer[i] = 1.f;
      } else if (rig == &rigs[2]) {
        if (c[0] > 2 * c[1])
          rgb[i] = (Tint){.048f * stripe, .85f * stripe, 1.03f * stripe};
        else
          rgb[i].b *= 1.32f;
      } else if (rig == &rigs[3]) {
        if (c[0] > 2 * c[1])
          rgb[i] = (Tint){stripe, .66f * stripe, .03f * stripe};
        else if (c[0] > 48)
          rgb[i] = lit(rgb[i], .27f);
      }
    }
    if (part == 3) {
      const float *uvs = (const float *)m->base - 2 * m->vertices;
      if (uvs[2 * v + 1] == -1.f)
        layer[i] = 2; // Textile on the otherwise rigid cockpit.
      else if (uvs[2 * v + 1] == -2.f)
        layer[i] = .75f; // Carbon, between the controls and stem.
    }
    if (part == 2) {
      if (rig == &rigs[0])
        layer[i] = -3;
      if (rig == &rigs[2])
        layer[i] = -1;
      if (rig == &rigs[3])
        layer[i] = -2;
    }
    if (moving) {
      unsigned id = m->first + v;
      float head = m->head ? m->head[v] / 255.f : 0;
      xyz[i] = PT((3 * (id % POSE_WIDTH) + .5f) / POSE_STRIDE, (id / POSE_WIDTH + .5f) / POSE_HEIGHT, head);
    } else {
      const int8_t *a = normals + 3 * v;
      xyz[i] = PT(a[0] / 127.f, a[1] / 127.f, a[2] / 127.f);
    }
  }
  named(geo, moving ? "sampleAt" : "facet", xyz, count, 3);
  if (moving) {
    memset(xyz, 0, count * sizeof *xyz);
    named(geo, "handDelta", xyz, count, 3);
    named(geo, "handNormal", xyz, count, 3);
  }
  named(geo, "pigment", rgb, count, 3);
  named(geo, "coating", layer, count, 1);
  bool hard = part == 2 || part == 13;
  bool cloth = part < 2 || part == 14;
  float finish[] = {cloth    ? .054f
                    : spokes ? .28f
                    : hard   ? .64f
                             : .39f,
                    cloth    ? 13
                    : spokes ? 18
                    : hard   ? 46
                             : 29,
                    hard    ? .32f
                    : cloth ? .06f
                            : .09f,
                    tyre         ? 1
                    : part == 13 ? -1
                                 : 0};
  int tex = tyre ? SOIL : m->map;
  cw_surface_set(mat, name, "finish", finish, 4);
  cw_surface_set_texture(mat, name, "colour", tex == PLAIN ? enamel : cw_res_texture(surface[tex]));
  cw_surface_set_texture(mat, name, "depth", rig->depth->texture);
  cw_surface_set_texture(mat, name, "grain", soilNoise);
  static const int reflection[] = {DAWN, EMBER, VISTA, REEF, MESA, FROST};
  cw_res backdrop = route == CROWNLINE ? townImages[0] : surface[reflection[route]];
  cw_surface_set_texture(mat, name, "horizon", cw_res_texture(backdrop));
  if (tyre)
    return;
  t3_material *silhouette = riderMaterial(moving, true);
  if (moving) {
    cw_surface_set_texture(mat, name, "poses", poses);
    cw_surface_set_texture(silhouette, "sbform", "poses", poses);
  }
  m->caster = t3_mesh_new(geo, silhouette);
  m->caster->base.frustum_culled = false;
  t3_object_add((t3_object *)rig->sunScene, m->caster);
  t3_release(m->caster);
  t3_release(silhouette);
}

// The surface registry owns a reference to each material. Drop those
// references before releasing the scene or switching to another route.
static void releaseKit(void) {
  for (int r = 0; r < riderCount; ++r) {
    Rig *rig = &rigs[r];
    for (int i = 0; i < rig->count; ++i) {
      Motion *m = &rig->parts[i];
      bool moving = m->poseCount > 1;
      cw_surface_remove(m->mesh->materials[0], riderProgram(moving, false));
      cw_surface_remove(m->caster->materials[0], riderProgram(moving, true));
    }
    t3_release(rig->sunScene);
    t3_release(rig->depth);
  }
  cw_surface_remove(tread->materials[0], "sbgear");
}
