// Helmet camera. The bar turns with the fork. Finger travel, pressure
// and the flex of each hose are part of the same indexed mesh.
static t3_material *controlsMaterial;
static t3_geometry *controlsGeometry;
static t3_object *controls;

static void makeControls(void) {
  static const cw_surface_param params[] = {{"sun", CW_SURFACE_VEC3},      {"sky", CW_SURFACE_VEC3},
                                            {"beam", CW_SURFACE_VEC3},     {"pressure", CW_SURFACE_VEC4},
                                            {"grain", CW_SURFACE_TEXTURE}, {"lacquer", CW_SURFACE_FLOAT},
                                            {"clay", CW_SURFACE_FLOAT},    {"trophy", CW_SURFACE_FLOAT}};
  if (!cw_surface_register(&(cw_surface_desc){.name = "sbpilot",
                                              .params = params,
                                              .param_count = sizeof params / sizeof params[0],
                                              .moves_vertices = true}))
    CW_FATAL("Cannot register cockpit");
  controlsMaterial = t3_mesh_lambert_material_new(0xffffff);
  controlsMaterial->side = T3_DOUBLE_SIDE;
  controlsMaterial->fog = false;
  if (!cw_surface_apply(controlsMaterial, "sbpilot") ||
      !cw_surface_set_texture(controlsMaterial, "sbpilot", "grain", soilNoise))
    CW_FATAL("Cannot light cockpit");
  cw_res parts = cw_res_load("cockpit.bin", CW_RES_BINARY);
  const cw_blob *blob = cw_res_blob(parts);
  if (!blob || blob->len < 8)
    CW_FATAL("Missing cockpit");
  const uint32_t *header = (const uint32_t *)blob->data;
  uint32_t vertices = header[0], count = header[1];
  if (!vertices || vertices > 65535 || vertices > MAXV || !count || count > 400000 || count % 3 ||
      blob->len != 8 + count * 2 + vertices * 20)
    CW_FATAL("Invalid cockpit");
  const uint16_t *indices = (const uint16_t *)(header + 2);
  for (unsigned i = 0; i < count; i++)
    if (indices[i] >= vertices)
      CW_FATAL("Invalid cockpit triangle");
  const int16_t *p = (const int16_t *)(indices + count);
  const int8_t *norm = (const int8_t *)(p + 3 * vertices);
  const uint8_t *finish = (const uint8_t *)(norm + 3 * vertices);
  const int8_t *motion = (const int8_t *)(finish + 7 * vertices);
  t3_geometry *geo = controlsGeometry = t3_geometry_new();
  for (unsigned i = 0; i < vertices; i++, p += 3)
    xyz[i] = PT(p[0] / 44000.f, p[1] / 44000.f, p[2] / 44000.f);
  t3_attribute *position = t3_attribute_new(T3_FLOAT32, xyz, vertices, 3);
  t3_geometry_set_attribute(geo, T3_ATTR_POSITION, position);
  t3_release(position);
  t3_attribute *faces = t3_attribute_new(T3_UINT16, indices, count, 1);
  t3_geometry_set_index(geo, faces);
  t3_release(faces);
  for (unsigned i = 0; i < vertices; i++, norm += 3, finish += 7) {
    xyz[i] = PT(norm[0] / 127.f, norm[1] / 127.f, norm[2] / 127.f);
    rgb[i] = t3_color_hex(finish[0] * 65536 + finish[1] * 256 + finish[2]);
    trailCoord[i] = (t3_vec4){finish[3] / 255.f, finish[4] / 255.f, finish[5] / 255.f, finish[6] / 255.f};
  }
  named(geo, "facet", xyz, vertices, 3);
  named(geo, "pigment", rgb, vertices, 3);
  named(geo, "polish", trailCoord, vertices, 4);
  for (unsigned i = 0; i < vertices; i++, motion += 4)
    trailCoord[i] =
        (t3_vec4){motion[0] * .00025f, motion[1] * .00025f, motion[2] * .00025f, motion[3] * .00025f};
  named(geo, "flex", trailCoord, vertices, 4);
  cw_res_release(parts);
}

// The rim and controls share the lens, with clearance for the forward
// arc of the hoses at full fork travel.
static const float barScale = .71f;
static void fitControls(void) {
  controls = (t3_object *)t3_mesh_new(controlsGeometry, controlsMaterial);
  t3_object_add((t3_object *)world, controls);
  t3_release(controls);
  t3_object_set_scale(controls, barScale, barScale, barScale);
  controls->frustum_culled = false;
  cw_surface_set(controlsMaterial, "sbpilot", "sun",
                 (float[]){day.direction.x, day.direction.y, day.direction.z}, 3);
  cw_surface_set(controlsMaterial, "sbpilot", "sky", (float[]){day.sky.r, day.sky.g, day.sky.b}, 3);
}
// The helmet lens compresses distance to the grips. Shift rim, cables
// and bars in a common coordinate frame so their motion agrees.
static P gripOffset(void) {
  Shoulders *body = &g.shoulders;
  return PT(-.316f * body->across.shift, .244f * body->down.shift + .123f * body->forward.shift,
            .278f * body->forward.shift);
}
static void pullLevers(float turn, float roll, float lift) {
  float pull = g.brakePull * (1 - turnProgress(g.hands.reach / .19f));
  float compress = tanhf(g.compression * 11);
  P stem = PT(.156f * turn, -.262f + .000543f * lift, -.402f - .014f * g.tuck);
  stem = add(mul(stem, barScale), gripOffset());
  stem = add(eye->base.position, t3_vec3_apply_quat(stem, eye->base.quaternion));
  t3_object_set_position(controls, stem.x, stem.y, stem.z);
  t3_quat q = t3_quat_multiply(eye->base.quaternion, t3_quat_from_axis_angle(PT(0, 0, 1), -roll));
  q = t3_quat_multiply(q, t3_quat_from_axis_angle(PT(0, 1, 0), -.58f * turn));
  q = t3_quat_multiply(q, t3_quat_from_axis_angle(PT(1, 0, 0), .093f * g.frontLift - .087f * compress - .41f * g.tap.pitch));
  t3_object_set_quaternion(controls, q);
  float sun = cloudCover(player->position);
  cw_surface_set(controlsMaterial, "sbpilot", "beam",
                 (float[]){day.beam.r * sun, day.beam.g * sun, day.beam.b * sun}, 3);
  cw_surface_set_float(controlsMaterial, "sbpilot", "lacquer", g.paint);
  cw_surface_set_float(controlsMaterial, "sbpilot", "trophy", g.river.active ? raceShell : 0);
  cw_surface_set_float(controlsMaterial, "sbpilot", "clay", g.river.clay[1]);
  cw_surface_set(controlsMaterial, "sbpilot", "pressure",
                 (float[]){pull * (g.height ? 0 : .78f), pull,
                           compress - .45f * g.frontLift - .56f * fminf(1, g.height),
                           g.trail ? (float)g.jersey : 0},
                 4);
}
