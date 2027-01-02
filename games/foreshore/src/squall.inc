// The near road is its own moving mirror. Render from a virtual eye
// below the current bank so wheels, the rival and oncoming lights have
// the same perspective in the wet seal as they do above it.
static t3_render_target *runoffView;
static t3_camera *runoffEye;

static void setWeather(bool wet, float seconds) {
  const char *receivers[] = {"fscoast",   "fsseal", "fsfrond", "fsboard", "fsleathers", "fsbank",   "fszinc",
                             "fstraffic", "fsdock", "fsshelf", "fssilk",  "fsdapple",   "fsdrizzle"};
  for (int k = 0; k < (int)(sizeof receivers / sizeof *receivers); k++)
    cw_surface_set_global(receivers[k], "squall", (float[]){wet, seconds}, 2);
  world->fog = marina->fog = wet ? t3_fog_linear(0x64778a, 12, 297) : t3_fog_linear(0x915f66, 23, 481);
  // The car's probe renders before the puddle pass, in a different
  // direction. Never sample yesterday's reflection while updating it.
  cw_surface_set(seal, "fsseal", "puddleEye", (float[]){0, 0, 0, 0}, 4);
  cw_surface_set_texture(seal, "fsseal", "puddle", grain);
}

static P reflectAxis(P axis, P N) { return add(axis, mul(N, -2 * dot(N, axis))); }

static void wetMirror(const Race *r, P origin, P forward) {
  if (!runoffView) {
    t3_render_target_options options = t3_render_target_options_default();
    options.type = T3_HALF_FLOAT_TYPE;
    runoffView = t3_render_target_new(1344, 756, &options);
    runoffEye = t3_perspective_camera_new(67, eye->aspect, .044f, 8500);
  }
  P foot = at(r->s, r->x, 0), N = unit(slope(r->s, r->x));
  P eyePoint = add(origin, mul(N, 2 * dot(t3_vec3_sub(foot, origin), N)));
  P F = reflectAxis(forward, N);
  P up = mul(reflectAxis(eye->base.up, N), -1);
  P R = unit(cross(F, up)), U = cross(R, F);
  // Leave room at the edge for a rough patch and a slight slope
  // mismatch when the next bend is banking the other way.
  float fov = fminf(114, eye->fov * 1.137f + 4);
  float invSpan = .5f / tanf(fov * .00872664626f);
  runoffEye->fov = fov;
  runoffEye->base.up = U;
  t3_camera_update_projection_matrix(runoffEye);
  t3_object_set_position(runoffEye, eyePoint.x, eyePoint.y, eyePoint.z);
  P look = add(eyePoint, F);
  t3_object_look_at(runoffEye, look.x, look.y, look.z);
  t3_object_set_position(sky, eyePoint.x, eyePoint.y, eyePoint.z);
  for (int part = builtFrom; part < COUNT; part++)
    pavement[part]->visible = false;
  t3_renderer_set_render_target(render, runoffView);
  t3_renderer_render(render, world, runoffEye);
  t3_renderer_set_render_target(render, NULL);
  t3_renderer_reset_bindings(render);
  for (int part = builtFrom; part < COUNT; part++)
    pavement[part]->visible = true;
  t3_object_set_position(sky, origin.x, origin.y, origin.z);
  cw_surface_set_texture(seal, "fsseal", "puddle", runoffView->texture);
  cw_surface_set(seal, "fsseal", "puddleEye", (float[]){eyePoint.x, eyePoint.y, eyePoint.z, 1}, 4);
  direction("fsseal", "puddleR", mul(R, invSpan / eye->aspect));
  direction("fsseal", "puddleU", mul(U, -invSpan));
  direction("fsseal", "puddleF", F);
}

static void clearWeather(void) {
  if (runoffView) {
    t3_release(runoffView);
    t3_release(runoffEye);
    runoffView = NULL;
    runoffEye = NULL;
  }
}
