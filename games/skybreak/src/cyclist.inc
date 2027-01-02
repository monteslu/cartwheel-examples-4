// All riders share bind data. Each gets a separate set of moving
// joints, with the pedal, crank and leg samples driven by one phase.
enum { PEDAL_SAMPLES = 24, PEDAL_FRAMES = 4 * PEDAL_SAMPLES };
typedef struct {
  t3_mesh *mesh, *caster;
  const uint8_t *poses, *base, *head, *cloth;
  unsigned poseCount, stride, first, vertices;
  int map;
} Motion;
typedef struct {
  Motion parts[15];
  const t3_mat4 *shell;
  int count;
  unsigned moving;
  t3_scene *sunScene;
  t3_render_target *depth;
  t3_object *body;
  t3_mesh *shadow, *ambient;
  float tyreLift;
  bool depthReady;
  t3_object *front, *rear, *crank, *left, *right;
} Rig;
static Rig rigs[FIELD];
static int riderCount;
static t3_object *helmetWheel;
static cw_res kit;
#include "riderlight.inc"
#include "helmet.inc"

static t3_object *mount(t3_object *root, float x, float y, float z) {
  t3_object *part = t3_object_new();
  t3_object_add(root, part);
  t3_object_set_position(part, x, y, z);
  t3_release(part);
  return part;
}
// Each part has a shared albedo followed by positions and normals per pose.
static void partMesh(Rig *rig, const uint8_t **cursor, int map) {
  Motion *motion = &rig->parts[rig->count++];
  const cw_blob *asset = cw_res_blob(kit);
  size_t remaining = asset->len - (size_t)(*cursor - asset->data);
  if (remaining < 12)
    CW_FATAL("Missing Skybreak mesh header");
  const uint32_t *header = (const uint32_t *)*cursor;
  unsigned vertices = header[0], indices = header[1], frames = header[2];
  if (!vertices || vertices > MAXV || !indices || indices % 3 || indices > 300000 ||
      frames != (rig->count <= 2 || rig->count == 15 ? PEDAL_FRAMES : 1u) ||
      12 + indices * 4 + vertices * 8 + ((vertices * 3 + 3) & ~3u) + frames * ((vertices * 9 + 3) & ~3u) >
          remaining)
    CW_FATAL("Invalid Skybreak mesh size");
  const uint32_t *idx = header + 3;
  const uint8_t *coords = (const uint8_t *)(idx + indices);
  motion->base = coords + vertices * sizeof *uv;
  motion->poses = motion->base + ((vertices * 3 + 3) & ~3u);
  motion->stride = (vertices * 9 + 3) & ~3u;
  motion->poseCount = frames;
  *cursor = motion->poses + frames * motion->stride;
  bool moving = frames > 1;
  motion->first = rig->moving;
  if (moving)
    rig->moving += vertices;
  motion->vertices = vertices;
  motion->map = map;
  const int16_t *p = (const int16_t *)motion->poses;
  for (unsigned i = 0; i < vertices; i++, p += 3) {
    xyz[i] = PT(p[0] * .0001f, p[1] * .0001f, p[2] * .0001f);
  }
  t3_geometry *geo = t3_geometry_new();
  t3_attribute *pos = t3_attribute_new(T3_FLOAT32, xyz, vertices, 3);
  t3_geometry_set_attribute(geo, T3_ATTR_POSITION, pos);
  t3_release(pos);
  named(geo, "paintUV", coords, vertices, 2);
  t3_attribute *index = t3_attribute_new(T3_UINT32, idx, indices, 1);
  t3_geometry_set_index(geo, index);
  t3_release(index);
  t3_material *mat = riderMaterial(moving, false);
  t3_mesh *mesh = t3_mesh_new(geo, mat);
  t3_object_add(parent, mesh);
  motion->mesh = mesh;
  t3_release(mesh);
  t3_release(geo);
  t3_release(mat);
}
static void fittings(Rig *rig, const uint8_t **cursor, t3_object *node) {
  parent = node;
  partMesh(rig, cursor, BIKE);
  partMesh(rig, cursor, PLAIN);
}
// The close lens resolves grit on individual lugs. Unwrap the tyre around
// its axle and split triangles at the seam. The hub keeps its original finish.
static void closeTyre(t3_geometry *geo) {
  if (geo->index->count > MAXV)
    CW_FATAL("Skybreak front tyre exceeds foreground vertex capacity");
  P *v = geo->attributes[T3_ATTR_POSITION]->array;
  const uint32_t *idx = geo->index->array;
  material(SOIL);
  for (int i = 0; i < geo->index->count; i += 3) {
    float start = atan2f(v[idx[i]].z, v[idx[i]].y);
    for (int k = 0; k < 3; k++) {
      P p = v[idx[i + k]];
      float angle = atan2f(p.z, p.y);
      if (angle - start > 3.14159f)
        angle -= 6.2831853f;
      if (angle - start < -3.14159f)
        angle += 6.2831853f;
      float radius = hypotf(p.z, p.y);
      float deposit = .74f + .18f * sinf(19 * angle + 92 * p.x) + .08f * cosf(73 * angle - 171 * p.x);
      treadSource[n] = idx[i + k];
      dustWear[n] = deposit * (radius > .372f ? .72f : radius > .347f ? 1.08f : .38f);
      vertex(p, WHITE, .51f + p.x * 2.65f, angle * .318309886f + .81f * (radius - .37f));
    }
  }
  t3_geometry *rim = t3_geometry_new();
  t3_attribute *pos = t3_attribute_new(T3_FLOAT32, xyz, n, 3);
  t3_geometry_set_attribute(rim, T3_ATTR_POSITION, pos);
  t3_release(pos);
  named(rim, "paintUV", uv, n, 2);
  t3_material *mat = riderMaterial(false, false);
  tread = t3_mesh_new(rim, mat);
  t3_object_add(parent, tread);
  t3_release(mat);
  t3_release(rim);
  t3_release(tread);
  n = 0;
}
static t3_object *bike(int j) {
  static const int jerseys[FIELD] = {RIVAL_KIT, JERSEY, TIDAL, AMBER};
  bool local = j == 1;
  Rig *rig = &rigs[j];
  if (!cw_res_blob(kit))
    CW_FATAL("Missing Skybreak rider data");
  const uint8_t *cursor = cw_res_blob(kit)->data;
  t3_object *body = mount((t3_object *)world, 0, 0, 0);
  *rig = (Rig){0};
  rig->sunScene = t3_scene_new();
  t3_render_target_options opts = t3_render_target_options_default();
  opts.samples = canMultisampleHDR() ? 4 : 0;
  opts.type = T3_HALF_FLOAT_TYPE;
  int shadowSize = opts.samples ? RES : 2 * RES;
  rig->depth = t3_render_target_new(shadowSize, shadowSize, &opts);
  parent = rig->body = body;
  partMesh(rig, &cursor, SUIT);
  partMesh(rig, &cursor, jerseys[j]);
  fittings(rig, &cursor, body);
  rig->front = mount(body, 0, .372f, -.799f);
  fittings(rig, &cursor, rig->front);
  // Both views share the actual front tyre, rotor and spokes. Keep a second
  // transform for the wide-angle helmet lens.
  if (local) {
    helmetWheel = mount((t3_object *)world, 0, 0, 0);
    parent = helmetWheel;
    closeTyre(rig->parts[4].mesh->geometry);
    t3_mesh *m = rig->parts[5].mesh;
    t3_mesh *copy = t3_mesh_new(m->geometry, m->materials[0]);
    t3_object_add(helmetWheel, copy);
    t3_release(copy);
  }
  rig->rear = mount(body, 0, .372f, .433f);
  fittings(rig, &cursor, rig->rear);
  rig->crank = mount(body, 0, .342f, 0);
  parent = rig->crank;
  partMesh(rig, &cursor, PLAIN);
  rig->left = mount(rig->crank, .105f, 0, .17f);
  rig->right = mount(rig->crank, -.105f, 0, -.17f);
  fittings(rig, &cursor, rig->left);
  fittings(rig, &cursor, rig->right);
  parent = body;
  partMesh(rig, &cursor, PLAIN); // Full-face helmet
  const cw_blob *blob = cw_res_blob(kit);
  size_t transforms = PEDAL_FRAMES * sizeof(t3_mat4);
  if (transforms > blob->len - (size_t)(cursor - blob->data))
    CW_FATAL("Missing Skybreak helmet motion");
  rig->shell = (const t3_mat4 *)cursor;
  cursor += transforms;
  partMesh(rig, &cursor, PLAIN); // Knee and elbow guards, socks
  for (int i = 0; i < 2; ++i) {
    Motion *part = &rig->parts[i];
    size_t count = part->mesh->geometry->attributes[T3_ATTR_POSITION]->count;
    if (count > blob->len - (size_t)(cursor - blob->data))
      CW_FATAL("Missing head weights");
    part->head = cursor;
    cursor += count;
  }
  parent = (t3_object *)world;
  if (blob->len - (size_t)(cursor - blob->data) != rig->parts[0].vertices)
    CW_FATAL("Missing trail shorts fabric coverage");
  rig->parts[0].cloth = cursor;
  rig->ambient = ambientShadow();
  rig->tyreLift = -1;
  rig->shadow = projectionMesh(t3_retain(rig->depth->texture));
  storePoses(rig);
  for (int i = 0; i < rig->count; i++)
    shadeKit(rig, i, false);
  if (local)
    shadeKit(rig, 4, true);
  return body;
}
static void pedal(Rig *rig, float phase, float distance) {
  t3_object_set_rotation(rig->front, -distance / .372f, 0, 0);
  t3_object_set_rotation(rig->rear, -distance / .372f, 0, 0);
  t3_object_set_rotation(rig->crank, -phase, 0, 0);
  t3_object_set_rotation(rig->left, phase, 0, 0);
  t3_object_set_rotation(rig->right, phase, 0, 0);
}
static inline P difference(P a, P b) { return PT(a.x - b.x, a.y - b.y, a.z - b.z); }
static void relight(Rig *rig, float phase, float s, bool visible, float inversion, float table) {
  P origin = rig->body->position;
  int index = (int)(rig - rigs);
  const Challenger *other = g.four.active && index != 1 ? &g.four.rider[index ? index - 1 : 0] : NULL;
  const Wheels *w = other ? &other->bike : &g.guide;
  rig->shadow->base.visible = rig->ambient->base.visible = false;
  if (fabsf(s - g.s) > 100)
    return;
  float transmission = cloudCover(origin);
  if (visible && rig->body->visible && fabsf(s - g.s) < 28 && (rig != &rigs[1] || bareRock())) {
    float air = rig == &rigs[1] ? g.height : uncut ? w->height : fmaxf(0, 1 - fabsf(rivalAir(route, s)));
    tyreShadow(rig->ambient, &rig->tyreLift, origin, s, air, rig != &rigs[1] ? 0 : g.frontLift,
               rig != &rigs[1] ? 0 : g.slide + 7.625f * g.drift);
  }
  float gradient = fmaxf(0, incline(s));
  float brace = .72f * gradient;
  if (rig == &rigs[1])
    brace += .85f * g.tuck + 4.6f * g.compression + .35f * g.height + .13f * fabsf(g.lean);
  else {
    float air = uncut ? 4 : rivalAir(route, s);
    float load = fmaxf(0, rig->front->position.y - .372f);
    brace += 7.6f * load + .78f * (uncut ? turnProgress(w->height * .86f) : fmaxf(0, 1 - air * air));
  }
  brace = fmaxf(0, fminf(1, brace));
  bool cast = visible && fabsf(s - g.s) < 28 && transmission > .15f;
  shadowX = unit(cross(day.direction, PT(0, 0, 1)));
  shadowY = cross(shadowX, day.direction);
  // Spot the exit before the frame turns. Counterlean above the
  // handlebar plane so the hands and pedal contacts stay fixed.
  float turn = tanhf(1.45f * (bearing(s + 9) - bearing(s)));
  float roll = rig != &rigs[1] ? -1.6f * bankAngle(s) : -.25f * g.lean - bankAngle(s);
  if (rig == &rigs[1]) {
    turn += 1.32f * g.kick - .95f * g.drift;
    if (g.trail) {
      // Hold the line of sight towards the exit as the back wheel
      // steps out. Absorb the bank with the hips under the chest.
      roll = wheelLean() - bankAngle(s);
      turn -= .34f * g.drift;
    }
    roll -= .68f * g.kick * turnProgress(g.height / .51f);
  } else if (table) {
    // Counter the bike with the torso. The helmet stays turned
    // towards the landing while the back wheel crosses the trail.
    turn += 8.6f * table;
    float counter = inBowl(&g, s) && w->takeoff > 40 && w->takeoff < 46
                        ? 5.17f : 3.38f;
    roll -= counter * table;
  }

  float tuck = rig == &rigs[1] ? turnProgress(g.frontLift / .83f) : 0;
  if (rig == &rigs[1] && g.trail) {
    float drop = fabsf(g.drift) * g.brakePull;
    brace += (1 - brace) * .77f * drop;
    tuck = fmaxf(tuck, .19f * drop);
  }
  float fold = 0;
  if (rig == &rigs[1] && g.trail && !g.flip) {
    // Load the outside leg, then hinge at the hips. Unfold the
    // elbows under braking. The hands stay on the authored grips.
    float speed = turnProgress((g.bike.speed - 9.4f) / 16.8f);
    float racing =
        speed * g.tuck * (1 - turnProgress(g.brakePull * 1.7f)) * (1 - turnProgress(g.frontLift / .16f));
    brace += (1 - brace) * turnProgress(racing / .26f);
    fold = .81f * turnProgress((racing - .26f) / .74f) * (1 - .31f * fabsf(g.lean));
  } else if ((rig == &rigs[0] || other) && (g.river.open || g.river.rain)) {
    float speed = turnProgress((w->speed - 9.4f) / 16.8f);
    float bank = other ? other->bank : g.duel.bank;
    float rate = other ? other->rate : g.duel.rate;
    float drag = other ? other->tuck : g.river.open ? ridgeTuck(&g, s) : rainTuck(s);
    float air = turnProgress(w->height / 1.27f);
    // Spot the line before the frame banks. Open the shoulders as
    // the outside leg bears the load, then tuck behind the visor.
    float carve = turnProgress(fabsf(bank) / .25f) * (1 - air);
    float fork = turnProgress((rig->front->position.y - .389f) / .055f);
    float racing = speed * drag * (1 - .34f * carve) * (1 - .61f * air);
    roll += bank * (1 - air);
    turn += .46f * tanhf(rate / 2.2f) * (1 - air);
    brace += (1 - brace) * turnProgress(racing / .26f);
    fold = .81f * turnProgress((racing - .26f) / .74f) * (1 - .79f * air);
    // Extend the elbows over the lip. Catch the rear wheel with
    // the hips on the way down, then let the fork take the load.
    float fall = turnProgress(-w->vertical / 7);
    tuck = (.14f + .32f * fall) * air + .12f * fork * (1 - air);
  }
  if (inversion > 0) {
    // Draw the heels and shoulders back on takeoff, tuck through
    // inversion, then extend the arms to absorb the landing.
    float t = inversion;
    float spin = sinf(3.141593f * t);
    brace += (1 - brace) * spin;
    tuck = fmaxf(tuck, .81f * turnProgress(t / .18f) * turnProgress((.53f - t) / .31f));
    if (rig == &rigs[1] && g.trail && g.turns >= 2) {
      // Move forward from the heel pull, then draw the bars up to the
      // chest. The third tap closes the remaining gap. Unfold from
      // the actual release frame, including on early releases.
      int age = g.tick - g.flipStart;
      float draw = turnProgress((age - g.second) / 9.f);
      float extend = fminf(17, fmaxf(1, .59f * (g.flip - g.extended)));
      float open = g.spot == 1 || g.spot == -1 ? turnProgress((age - g.extended) / extend) : 0;
      float curl = .78f;
      if (g.turns == 3)
        curl += .22f * turnProgress((age - g.third) / 10.f);
      tuck *= 1 - draw;
      brace += (1 - brace) * draw;
      fold = curl * turnProgress((age - g.second - 9) / 12.f) * (1 - open);
      if (g.spot == 1)
        brace *=
            1 - .75f * turnProgress((age - g.extended - extend) / fmaxf(7, g.flip - g.extended - extend));
    } else if (rig != &rigs[1] || g.spot == 1)
      brace *= 1 - .75f * turnProgress((t - .64f) / .32f);
  }
  if (rig == &rigs[1] && g.hands.reach) {
    float fixed = turnProgress(g.hands.reach / .22f);
    brace += (1 - brace) * fixed;
    roll *= 1 - fixed;
    fold *= 1 - fixed;
    tuck *= 1 - fixed;
  }
  float stance = brace + (2 - brace) * tuck;
  float low = fminf(1, stance), rear = fmaxf(0, stance - 1);
  // Only one side of the braced pose can be active at a time.
  // Follow the same blend at the base of the helmet as on the skin.
  brace = stance >= 1 ? rear - fold : low;
  rear = stance >= 1 ? fmaxf(0, brace) : 0;
  fold = stance >= 1 ? fmaxf(0, -brace) : 0;
  P neck =
      PT(.005f * sinf(phase), 1.5891f - .0556f * low - .1384f * rear - .1244f * fold + .008f * cosf(2 * phase),
         -.348f + .0501f * low + .1454f * rear - .0598f * fold);
  float t = phase * (PEDAL_SAMPLES / 6.2831853f);
  int frame = ((int)floorf(t) % PEDAL_SAMPLES + PEDAL_SAMPLES) % PEDAL_SAMPLES;
  int start = stance >= 1 ? PEDAL_SAMPLES : 0;
  float pedal[] = {(start + frame) / (float)PEDAL_FRAMES,
                   (start + (frame + 1) % PEDAL_SAMPLES) / (float)PEDAL_FRAMES, t - floorf(t), brace};
  float lean[] = {cosf(-.43f * turn), sinf(-.43f * turn), cosf(-.46f * roll), sinf(-.46f * roll)};
  t3_object_update_matrix_world(rig->body, true);
  t3_mat4 forward =
      helmetPose(rig->shell, start + frame, start + (frame + 1) % PEDAL_SAMPLES, pedal[2], brace, neck, lean);
  t3_mat4 head;
  t3_mat4_multiply(&head, &rig->body->matrix_world, &forward);
  t3_object_set_matrix_world(rig->parts[13].mesh, &head);
  for (int i = 0; i <= rig->count; i++) {
    bool tyre = i == rig->count;
    if (tyre && rig != &rigs[1])
      break;
    Motion *m = &rig->parts[tyre ? 4 : i];
    bool moving = m->poseCount > 1;
    if (cast && !tyre)
      t3_object_set_matrix_world(m->caster, &m->mesh->base.matrix_world);
    for (int shadow = 0; shadow <= (!tyre && cast); ++shadow) {
      const char *name = riderProgram(moving, shadow);
      t3_material *mat = (shadow ? m->caster : tyre ? tread : m->mesh)->materials[0];
      cw_surface_set(mat, name, "origin", (float[]){origin.x, origin.y, origin.z}, 3);
      if (!shadow)
        cw_surface_set(
            mat, name, "beam",
            (float[]){day.beam.r * transmission, day.beam.g * transmission, day.beam.b * transmission}, 3);
      if (!shadow)
        cw_surface_set_float(mat, name, "clay", g.river.clay[rig == &rigs[1]]);
      if (!shadow && !tyre && i >= 4 && i <= 7)
        cw_surface_set_float(mat, name, "disc", g.phase == RACING && !g.scope && !replay);
      if (!shadow && (i == 2 || i == 3 || i == 13) && rig == &rigs[1])
        cw_surface_set_float(mat, name, "lacquer", i == 2 ? g.paint : g.river.active ? raceShell : 0);
      if (moving) {
        cw_surface_set(mat, name, "pedal", pedal, 4);
        cw_surface_set(mat, name, "neck", (float[]){neck.x, neck.y, neck.z}, 3);
        cw_surface_set(mat, name, "lean", lean, 4);
        if (!shadow && m->map == JERSEY)
          cw_surface_set_float(mat, name, "jersey", g.jersey);
      }
    }
  }
  if (cast) {
    rig->shadow->materials[0]->opacity = .67f * transmission;
    projectShadow(rig->shadow, origin, s);
  }
}
static void lightRiders(void) {
  shadowX = unit(cross(day.direction, PT(0, 0, 1)));
  shadowY = cross(shadowX, day.direction);
  for (int i = 0; i < 4; ++i) {
    const char *name = riderProgram(i % 2, i >= 2);
    cw_surface_set_global(name, "sun", (float[]){day.direction.x, day.direction.y, day.direction.z}, 3);
    if (i >= 2)
      continue;
    cw_surface_set_global(name, "sky", (float[]){day.sky.r, day.sky.g, day.sky.b}, 3);
    cw_surface_set_global(name, "crossU", (float[]){shadowX.x, shadowX.y, shadowX.z}, 3);
    cw_surface_set_global(name, "crossV", (float[]){shadowY.x, shadowY.y, shadowY.z}, 3);
  }
}
static void sunlightPass(void) {
  t3_renderer_set_clear_color(render, 0, 0);
  for (int i = 0; i < riderCount; i++) {
    Rig *rig = &rigs[i];
    if (!rig->shadow->base.visible) {
      // A solo start in shade may have no caster for several seconds.
      // The rider and the grass still sample the texture. Back it with
      // an empty target until direct sunlight returns, even for an
      // opponent that never appears in this mode.
      if (!rig->depthReady) {
        t3_renderer_set_render_target(render, rig->depth);
        t3_renderer_clear(render, true, true, false);
        rig->depthReady = true;
      }
      continue;
    }
    P p = rig->body->position;
    P source = add(p, mul(day.direction, 4.5f));
    sunLens->base.up = mul(shadowY, -1);
    t3_object_set_position(sunLens, source.x, source.y, source.z);
    t3_object_look_at(sunLens, p.x, p.y, p.z);
    t3_renderer_set_render_target(render, rig->depth);
    t3_renderer_render(render, rig->sunScene, sunLens);
    rig->depthReady = true;
  }
}
