// A sheared lattice of independent world columns. The line through
// every drop has the same prevailing wind. Random spacing, phase,
// velocity and position keep them moving continuously across cells.
// Reconstruct at the simulation tick so scrubbing preserves the rain.
enum { DROPS = 9200 };
static struct {
  t3_mesh *mesh;
  t3_material *mist;
  t3_attribute *points, *details;
  P origin, forward, right, up, motion;
  int count, droplets;
  float focal;
} shower;

static void makeSpray(void) {
  static const cw_surface_param params[] = {LAMP_PARAMS, BEAM_PARAMS, {"grain", CW_SURFACE_TEXTURE}};
  t3_material *m = shower.mist = layer("fsdrizzle", params, (int)(sizeof params / sizeof *params));
  cw_surface_set_texture(m, "fsdrizzle", "grain", grain);
  beam("fsdrizzle", m);
  m->transparent = true;
  m->depth_write = false;
  t3_geometry *geo = t3_geometry_new();
  static t3_vec4 empty[DROPS * 6];
  _Static_assert(DROPS * 6 <= MAXV, "Rain geometry allocation exceeds the staging array");
  shower.points = t3_attribute_new(T3_FLOAT32, xyz, 6 * DROPS, 3);
  shower.details = t3_attribute_new(T3_FLOAT32, empty, 6 * DROPS, 4);
  shower.points->usage = shower.details->usage = T3_DYNAMIC_DRAW;
  t3_geometry_set_attribute(geo, T3_ATTR_POSITION, shower.points);
  t3_geometry_set_named_attribute(geo, "droplet", shower.details);
  shower.mesh = t3_mesh_new(geo, m);
  shower.mesh->base.frustum_culled = false;
  shower.mesh->base.visible = false;
  t3_object_add((t3_object *)world, shower.mesh);
  t3_release(shower.points);
  t3_release(shower.details);
  t3_release(geo);
  t3_release(shower.mesh);
}
static float wetRandom(int id, int seed) { return .5f + .5f * rand2(id, seed); }
static float frontOfLens(P point) {
  P q = t3_vec3_sub(point, shower.origin);
  float d = dot(q, shower.forward);
  if (d < .267f)
    return 0;
  float half = d * shower.focal;
  if (fabsf(dot(q, shower.right)) > half * 1.89f + .673f || fabsf(dot(q, shower.up)) > half + .521f)
    return 0;
  return d;
}
static void droplet(P p, P length, P width, float alpha, float kind) {
  if (shower.count == DROPS || alpha < .0016f)
    return;
  P *v = shower.points->array;
  t3_vec4 *a = shower.details->array;
  static const int corners[6][2] = {{-1, -1}, {-1, 1}, {1, 1}, {-1, -1}, {1, 1}, {1, -1}};
  int k = 6 * shower.count++;
  for (int j = 0; j < 6; j++, k++) {
    float x = corners[j][0], y = corners[j][1];
    v[k] = add(p, add(mul(length, y), mul(width, x)));
    a[k] = (t3_vec4){x, y, alpha, kind};
  }
}
static void curtain(float t, float step, int density) {
  const float sx = .314f, sz = -.147f;
  float u = shower.origin.x - sx * shower.origin.y, v = shower.origin.z - sz * shower.origin.y;
  int col = (int)floorf(u / step), row = (int)floorf(v / step);
  for (int x = col - 3; x <= col + 3; x++)
    for (int y = row - 3; y <= row + 3; y++) {
      int cell = (x * 14317 + y * 43) * 31 + density;
      for (int i = 0; i < density; i++) {
        int k = cell + i * 257;
        float pace = 7.79f + wetRandom(k, 19) * 4.73f;
        float cycle = (1.76f + wetRandom(k, 67) * .915f) * step;
        float start = cycle * wetRandom(k, 9) - pace * t;
        float dy = start - shower.origin.y;
        dy -= cycle * floorf(dy / cycle + .5f);
        float h = shower.origin.y + dy;
        P p = PT((x + wetRandom(k, 103)) * step + sx * h, h, (y + wetRandom(k, 79)) * step + sz * h);
        float d = frontOfLens(p);
        if (d <= 0)
          continue;
        float fade = ease((.5f * cycle - fabsf(dy)) / (step * .409f)) * ease((d - .52f) / 1.79f) *
                     ease((2.75f * step - d) / step);
        if (fade < .013f)
          continue;
        // Camera velocity contributes to exposure. Even the same drop
        // traces a different slant when a rider turns across the wind.
        P velocity = t3_vec3_sub(PT(-sx * pace, -pace, -sz * pace), shower.motion);
        P a = mul(velocity, .00273f + wetRandom(k, 47) * .00312f);
        P side = cross(t3_vec3_sub(p, shower.origin), a);
        float w = (.00066f * d * shower.focal + .00136f) * (.84f + wetRandom(k, 55) * .39f);
        side = mul(side, w / sqrtf(.0000001f + dot(side, side)));
        float alpha = fade * (.067f + .164f * wetRandom(k, 31)) * (.429f + .71f * ease((14 - d) / 13));
        droplet(p, a, side, alpha, 0);
      }
    }
}

// Emission moves with each contact patch. A water-loaded slide throws
// droplets to the outside. Fog trails a passing car beyond its bumper.
static void plume(P patch, P aft, P side, int id, float t, float speed, float load, float scrub, bool car) {
  int count = car ? 254 : 106;
  float throwSpeed = speed * (car ? .821f : .572f);
  for (int j = 0; j < count; j++) {
    int k = id * 431 + j;
    float life = (car ? .418f : .216f) * (.713f + wetRandom(k, 61) * .504f);
    float cycle = t / life + wetRandom(k, 36);
    float q = cycle - floorf(cycle);
    int burst = (int)floorf(cycle) * 4141 + k;
    float age = q * life;
    float mass = wetRandom(burst, 18);
    float reach = throwSpeed * age * (.271f + .927f * mass);
    float pressure = load * .637f + scrub * .71f;
    float across = (car ? 1.94f : .64f) * (wetRandom(burst, 88) + .28f * rand2(burst, 41));
    float w = age * (across + .417f * load + scrub * 1.74f);
    float lift = (car ? 2.23f : 1.08f) * (.22f + wetRandom(burst, 23)) * (.71f + .67f * pressure);
    float y = age * (lift - 4.905f * age);
    if (y < -.039f)
      continue;
    P p = add(add(patch, mul(side, w)), add(mul(aft, reach), PT(0, y + .016f, 0)));
    if (!frontOfLens(p))
      continue;
    float density = ease((1 - q) / .814f) * (.269f + .869f * load + .378f * scrub) * ease((speed - 1) / 9);
    if (j % 3 == 0) {
      float r = (car ? .113f : .047f) + q * (car ? .683f : .244f);
      P centre = add(p, mul(shower.up, .314f * r));
      droplet(centre, mul(shower.up, .782f * r), mul(shower.right, r * (1.07f + .651f * mass)),
              (.013f + .025f * wetRandom(burst, 70)) * density, 1);
    } else {
      P streak = add(mul(aft, .014f * mass + .006f), PT(0, .0065f * (lift - 9.81f * age), 0));
      float radius = (car ? .0071f : .0033f) * (.613f + mass);
      droplet(p, streak, mul(shower.right, radius), (.18f + .23f * mass) * density, .331f);
    }
  }
}

static void commitSpray(void) {
  shower.mesh->base.visible = shower.count > 0;
  shower.mesh->geometry->draw_count = 6 * shower.count;
  shower.points->version++;
  shower.details->version++;
}

static void drawSpray(const Race *run, int car, P origin, P forward, float t, bool rail, float motion) {
  shower.origin = origin;
  shower.forward = forward;
  shower.right = unit(cross(forward, eye->base.up));
  shower.up = cross(shower.right, forward);
  shower.focal = tanf(eye->fov * .00872664626f);
  shower.count = 0;
  float dx = road(run->s + 1) - road(run->s);
  float dy = grade(run->s + 1) - grade(run->s);
  shower.motion = mul(PT(dx, dy, -1), run->speed * motion);
  if (!rail)
    shower.motion.x += run->vx * motion;
  curtain(t, 7.47f, 242);
  curtain(t, 2.93f, 103);
  for (int rider = 0; rider < 3; rider++) {
    bool vehicle = rider == 2;
    if (vehicle && !cars[car]->visible)
      continue;
    Rig *rig = &rigs[rider == 1];
    float s = vehicle ? traffic(car, run->ticks) : rider ? run->rival : run->s;
    float x = vehicle ? lane(car) : rider ? run->rivalX : run->x;
    float angle = heading(s);
    float water = runoff(s, x);
    float scrub = vehicle ? 0 : rider ? run->blue.slide : run->slide;
    float speed = vehicle ? 12 + car % 3 : rider ? run->rivalSpeed : run->speed;
    if (!vehicle && motion < 1) {
      speed *= motion * (rider ? .835f : 1);
      if (speed < 1)
        continue;
    }
    P aft = unit(t3_vec3_sub(at(s - 1, x, 0), at(s + 1, x, 0)));
    if (vehicle)
      aft = mul(aft, -1);
    P across = PT(cosf(angle), 0, sinf(angle));
    for (int j = 0; j < 4; j++) {
      int dir = j % 2 ? 1 : -1;
      P p;
      if (vehicle) {
        p = t3_vec3_apply_mat4(PT(0, 0, 0), &wheel[car][j]->matrix_world);
        p = add(p, mul(t3_vec3_transform_direction(PT(0, -1, 0), &cars[car]->matrix_world), .319f));
      } else
        p = t3_vec3_apply_mat4(PT(.123f * dir, -.047f, 0), &rig->axle[j / 2]->matrix_world);
      plume(p, aft, mul(across, dir), rider * 4 + j, t, speed, water, scrub, vehicle);
    }
  }
  shower.droplets = shower.count;
  commitSpray();
}
static void clearSpray(void) {
  cw_surface_remove(shower.mist, "fsdrizzle");
  t3_release(shower.mist);
}
