// A translucent rider shares the player's geometry and posture atlas.
// It moves on its own clock. It has no collision body, dust, shadow,
// draft or contact with live grass and leaves the red rider unchanged.
static Rig paceBike;
static t3_material *pacePaint[2];
static const char *paceSurface(int moving) { return moving ? "sbghost" : "sbgwheel"; }

static void prepareGhost(void) {
  static const cw_surface_param params[] = {{"sun", CW_SURFACE_VEC3},      {"veil", CW_SURFACE_FLOAT},
                                            {"poses", CW_SURFACE_TEXTURE}, {"pedal", CW_SURFACE_VEC4},
                                            {"neck", CW_SURFACE_VEC3},     {"lean", CW_SURFACE_VEC4}};
  for (int i = 0; i < 2; i++) {
    if (!cw_surface_register(&(cw_surface_desc){
            .name = paceSurface(i), .params = params, .param_count = i ? 6 : 2, .moves_vertices = i != 0}))
      CW_FATAL("Cannot register personal best");
    t3_material *m = pacePaint[i] = t3_mesh_lambert_material_new(0xffffff);
    m->transparent = true;
    m->depth_write = false;
    m->fog = false;
    m->side = T3_DOUBLE_SIDE;
    if (!cw_surface_apply(m, paceSurface(i)))
      CW_FATAL("Cannot apply personal best");
  }
}
static void makeGhost(void) {
  Rig *src = &rigs[1], *dest = &paceBike;
  dest->body = mount((t3_object *)world, 0, 0, 0);
  dest->body->visible = false;
  dest->front = mount(dest->body, 0, .372f, -.799f);
  dest->rear = mount(dest->body, 0, .372f, .433f);
  dest->crank = mount(dest->body, 0, .342f, 0);
  dest->left = mount(dest->crank, .105f, 0, .17f);
  dest->right = mount(dest->crank, -.105f, 0, -.17f);
  for (int i = 0; i < src->count; i++) {
    Motion *piece = &src->parts[i];
    t3_object *at = piece->mesh->base.parent;
    t3_object *hub = at == src->front   ? dest->front
                     : at == src->rear  ? dest->rear
                     : at == src->crank ? dest->crank
                     : at == src->left  ? dest->left
                     : at == src->right ? dest->right
                                        : dest->body;
    t3_mesh *m = t3_mesh_new(piece->mesh->geometry, pacePaint[piece->poseCount > 1]);
    m->base.frustum_culled = false;
    t3_object_add(hub, m);
    t3_release(m);
  }
  cw_surface_set_texture(pacePaint[1], "sbghost", "poses", poses);
  for (int i = 0; i < 2; i++)
    cw_surface_set(pacePaint[i], paceSurface(i), "sun",
                   (float[]){day.direction.x, day.direction.y, day.direction.z}, 3);
}
static void rideGhost(void) {
  paceBike.body->visible = false;
  ghostVisible = 0;
  if (!ghostActive || demo || replay || g.phase != RACING || g.tick >= finishTick)
    return;
  float s = ghost.s;
  float diff = wheelDistance(s) - wheelDistance(g.s);
  float separation = hypotf(diff, ghost.x - g.x);
  float amount = turnProgress((separation - .86f) / 1.78f) * turnProgress((73 - diff) / 24) *
                 turnProgress((diff + 5) / 4) * turnProgress((finishTick - g.tick) / 18.f);
  if (amount < .008f)
    return;
  ghostVisible = 1;
  paceBike.body->visible = true;
  float slope = incline(s), bearingG = bearing(s);
  P base = add(ground(s, ghost.x), mul(uphillNormal(s, slope), 1.65f * ghost.height));
  t3_object_set_position(paceBike.body, base.x, base.y, base.z);
  float lean = .23f * tanhf(ghost.slide * .4f);
  float roll = -bankAngle(s) - lean + .36f * sinf(ghost.spin * 3.141593f);
  pose(paceBike.body, slope - .26f * ghost.height, -bearingG - .078f * ghost.slide, ghost.spin, roll);
  if (ghost.flip)
    somersault(paceBike.body, ghost.flip, 1);
  float phase = fmodf(s * .49f, 6.2831853f);
  pedal(&paceBike, phase, wheelDistance(s));
  for (int i = 0; i < 2; i++)
    cw_surface_set_float(pacePaint[i], paceSurface(i), "veil", amount * .82f);
  float t = phase * (PEDAL_SAMPLES / 6.2831853f);
  int frame = (int)t % PEDAL_SAMPLES;
  float brace = fminf(1, .72f * fmaxf(0, slope) + .35f * ghost.height);
  float turn = tanhf(1.45f * (bearing(s + 9) - bearingG));
  cw_surface_set(pacePaint[1], "sbghost", "pedal",
                 (float[]){frame / (float)PEDAL_FRAMES, ((frame + 1) % PEDAL_SAMPLES) / (float)PEDAL_FRAMES,
                           t - floorf(t), brace},
                 4);
  cw_surface_set(pacePaint[1], "sbghost", "neck",
                 (float[]){0, 1.589f - .110f * brace, -.348f + .085f * brace}, 3);
  cw_surface_set(pacePaint[1], "sbghost", "lean",
                 (float[]){cosf(-.43f * turn), sinf(-.43f * turn), cosf(-.46f * roll), sinf(-.46f * roll)},
                 4);
}
static void releaseGhost(void) {
  for (int i = 0; i < 2; i++) {
    cw_surface_remove(pacePaint[i], paceSurface(i));
    t3_release(pacePaint[i]);
  }
}
