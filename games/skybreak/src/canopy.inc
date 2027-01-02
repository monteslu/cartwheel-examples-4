// One moving orthographic view of the near trail. The sun sees exactly
// the same cut grass, crushed stems, petals and gravel as the riding lens.
// Each mesh shares a strip's dynamic buffers, including pressure edits.
enum { LEAF_RES = 4096, LEAF_RADIUS = 9 };
static t3_material *canopyMaterial[GRASSES], *postMaterial;
static t3_render_target *canopyDepth;
static t3_camera *canopyEye;
static t3_scene *canopyScene;
static struct {
  t3_mesh *plant, *caster;
} canopies[PATCHES * 5 + TRAPS + RACE_COURSES];
static int canopyCount;
static void makeCanopy(void) {
  static const cw_surface_param params[] = {
      {"sun", CW_SURFACE_VEC3}, {"wind", CW_SURFACE_FLOAT}, {"grove", CW_SURFACE_VEC4}};
  for (int i = 0; i < GRASSES; ++i)
    canopyMaterial[i] = grassSurface(leafDepth[i], params, sizeof params / sizeof params[0]);
  static const cw_surface_param flag[] = {{"sun", CW_SURFACE_VEC3}, {"grove", CW_SURFACE_VEC4}};
  if (!cw_surface_register(&(cw_surface_desc){.name = "sbpost", .params = flag, .param_count = 2}))
    CW_FATAL("Could not register timing shadows");
  postMaterial = t3_mesh_lambert_material_new(0xffffff);
  postMaterial->side = T3_DOUBLE_SIDE;
  postMaterial->fog = false;
  if (!cw_surface_apply(postMaterial, "sbpost"))
    CW_FATAL("Could not apply timing shadows");
  canopyDepth = t3_render_target_new(LEAF_RES, LEAF_RES, NULL);
  canopyEye = t3_orthographic_camera_new(-LEAF_RADIUS, LEAF_RADIUS, LEAF_RADIUS, -LEAF_RADIUS, .01f, 64);
}
static void releaseCanopy(void) {
  for (int i = 0; i < GRASSES; ++i) {
    cw_surface_remove(canopyMaterial[i], leafDepth[i]);
    t3_release(canopyMaterial[i]);
  }
  cw_surface_remove(postMaterial, "sbpost");
  t3_release(postMaterial);
  t3_release(canopyEye);
  t3_release(canopyDepth);
}
static t3_mesh *registerCaster(t3_mesh *plant, t3_material *shader) {
  if (canopyCount >= (int)(sizeof canopies / sizeof canopies[0]))
    CW_FATAL("Too many strips for leaf shadow pass");
  t3_mesh *caster;
  if (plant->base.type == T3_INSTANCED_MESH) {
    t3_instanced_mesh *patch = (t3_instanced_mesh *)plant;
    t3_instanced_mesh *depth = t3_instanced_mesh_new(plant->geometry, shader, 1);
    t3_release(depth->instance_matrix);
    depth->instance_matrix = t3_retain(patch->instance_matrix);
    caster = &depth->mesh;
  } else
    caster = t3_mesh_new(plant->geometry, shader);
  caster->base.frustum_culled = false;
  t3_object_add((t3_object *)canopyScene, caster);
  canopies[canopyCount].plant = plant;
  canopies[canopyCount++].caster = caster;
  t3_release(caster);
  return caster;
}
static void registerLeaves(t3_mesh *plant) { registerCaster(plant, canopyMaterial[TUSSOCK]); }
static void registerPosts(void) {
  if (route != CROWNLINE || !uncut)
    return;
  for (int i = 0; i < TRAPS; ++i)
    registerCaster(speedPosts[i], postMaterial);
  for (int i = 0; i < RACE_COURSES; ++i)
    registerCaster(riverGate[i], postMaterial);
}
static void canopyReceiver(t3_material *m, const char *name, const float *origin) {
  cw_surface_set(m, name, "grove", origin, 4);
  cw_surface_set(m, name, "axisU", (float[]){shadowX.x, shadowX.y, shadowX.z}, 3);
  cw_surface_set(m, name, "axisV", (float[]){shadowY.x, shadowY.y, shadowY.z}, 3);
  cw_surface_set_texture(m, name, "canopy", canopyDepth->texture);
}
static void canopyPass(void) {
  // Anchor to the ground through jumps and snap to whole light texels.
  // The pattern therefore stays fixed on the ground as the lens moves.
  P p = ground(g.s + 3.2f, g.x * .46f);
  float texel = (2.f * LEAF_RADIUS) / LEAF_RES;
  float u = dot(p, shadowX), v = dot(p, shadowY);
  p = add(p, mul(shadowX, roundf(u / texel) * texel - u));
  p = add(p, mul(shadowY, roundf(v / texel) * texel - v));
  P source = add(p, mul(day.direction, 32));
  canopyEye->base.up = mul(shadowY, -1);
  t3_object_set_position(canopyEye, source.x, source.y, source.z);
  t3_object_look_at(canopyEye, p.x, p.y, p.z);
  for (int i = 0; i < canopyCount; i++) {
    t3_mesh *plant = canopies[i].plant;
    t3_mesh *caster = canopies[i].caster;
    caster->base.visible = plant->base.visible && plant->geometry->draw_count != 0;
    if (plant->base.type == T3_INSTANCED_MESH)
      ((t3_instanced_mesh *)caster)->count = ((t3_instanced_mesh *)plant)->count;
  }
  float origin[] = {p.x, p.y, p.z, .5f / LEAF_RADIUS};
  float seconds = windSeconds();
  for (int i = 0; i < GRASSES; ++i) {
    cw_surface_set_float(canopyMaterial[i], leafDepth[i], "wind", seconds);
    cw_surface_set(canopyMaterial[i], leafDepth[i], "grove", origin, 4);
    cw_surface_set(canopyMaterial[i], leafDepth[i], "sun",
                   (float[]){day.direction.x, day.direction.y, day.direction.z}, 3);
    cw_surface_set_texture(blades[i], bladeName[i], "canopy", canopyDepth->texture);
    cw_surface_set(blades[i], bladeName[i], "grove", origin, 4);
  }
  cw_surface_set(postMaterial, "sbpost", "grove", origin, 4);
  cw_surface_set(postMaterial, "sbpost", "sun", (float[]){day.direction.x, day.direction.y, day.direction.z},
                 3);
  canopyReceiver(trailMaterial, "sbtread", origin);
  canopyReceiver(cragMaterial, "sbcrag", origin);
  if (route == CROWNLINE)
    canopyReceiver(parkMaterial, "sbcrown", origin);
  t3_renderer_set_render_target(render, canopyDepth);
  t3_renderer_render(render, canopyScene, canopyEye);
}
