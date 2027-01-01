// Keep contact samples in course coordinates so the trail persists in the
// world after a turn or takeoff. Record at simulation rate, even on slow frames.
enum { TRAIL_TICKS = 30 };
typedef struct {
  float s, x, force, drift, smear;
} ContactSample;
static ContactSample track[FIELD][TRAIL_TICKS];
static t3_mesh *dust[FIELD][TRAIL_TICKS], *chips;
static float rivalLine(float t, float s) { return riderLine(&g, t, s); }
// Retain the line actually taken while passing, including the swerve around
// the player. Quarter-metre samples also cover strips streamed in much later.
static float wheelLine[OPPONENTS][MAX_STATIONS * 4];
static int racers(void) { return g.cup ? OPPONENTS : 1; }
static float station(int i) { return i ? g.pack[i].s : g.rival; }
static float lateralLine(int i) { return i ? g.pack[i].x : rivalLine(g.rival, g.s); }
static int model(int i) { return i ? i + 1 : 0; }
static void seedTracks(void) {
  memset(track, 0, sizeof track);
  for (int i = 0; i < racers(); i++) {
    float x = lateralLine(i), s = station(i);
    track[model(i)][g.tick % TRAIL_TICKS] = (ContactSample){s, x, 0, 0, 0};
    if (!g.tick && g.cup) {
      for (int j = 0; j <= 4 * s; ++j)
        wheelLine[i][j] = x;
    }
  }
}
static void recordTrail(bool braking, bool landed) {
  int j = g.tick % TRAIL_TICKS;
  for (int rider = 0; rider < racers(); rider++) {
    int id = model(rider);
    ContactSample last = track[id][(j + TRAIL_TICKS - 1) % TRAIL_TICKS];
    if (g.tick == 1 && !g.cup)
      last = (ContactSample){6.5f, rivalLine(6.5f, 0), 0, 0, 0};
    float line = lateralLine(rider), now = station(rider);
    for (int i = (int)(4 * last.s) + 1; i <= 4 * now && i < MAX_STATIONS * 4; i++)
      wheelLine[rider][i] = last.x + (line - last.x) * (.25f * i - last.s) / (now - last.s);
    float flight = g.trail ? (g.guide.airTicks ? 0 : 4) : rivalAir(g.route, now);
    float impact = fmaxf(0, 1 - 3 * fabsf(flight - 1));
    float amount = fabsf(flight) < 1 || now <= last.s ? 0 : .56f + 1.58f * impact;
    track[id][j] = (ContactSample){now, line, amount, 0, 0};
  }
  float slip = fminf(1, fabsf(g.slide) * .27f);
  float weight = .38f + slip * .56f + .63f * braking + 1.7f * landed;
  float force = g.height || g.phase == FALL ? 0 : weight * fminf(1, g.speed * .084f);
  // Rear contact moves out under the frame as it pivots about the fork.
  float rear = .433f - 1.232f * (1 - cosf(.61f * g.drift));
  float stride = fmaxf(1, wheelDistance(g.s + .5f) - wheelDistance(g.s - .5f));
  float x = g.x - 1.232f * sinf(.61f * g.drift) - .433f * sinf(.08f * g.slide);
  track[1][j] = (ContactSample){g.s - rear / stride, x, force, -.47f * g.slide - 1.5f * g.drift,
                                fmaxf(fabsf(g.drift), g.sideways / 42.f)};
}
static void spray(void) {
  material(PUFF);
  opacity = .08f;
  Tint tint = t3_color_hex(
      ((unsigned[]){0xe5ba90, 0xedac79, 0xd8b895, 0xe7ccb1, 0xf4905e, 0xe2eeff, 0xd3ba85})[route]);
  for (int i = 0; i < FIELD; i++)
    for (int j = 0; j < TRAIL_TICKS; j++) {
      panel(PT(-.52f, .48f, 0), PT(.52f, .48f, 0), PT(.52f, -.48f, 0), PT(-.52f, -.48f, 0), tint);
      dust[i][j] = (t3_mesh *)flush();
    }
  opacity = 1;
  material(PLAIN);
  for (int j = 0; j < FIELD * TRAIL_TICKS * 4; j++)
    tri(PT(0, 0, 0), PT(0, 0, 0), PT(0, 0, 0), WHITE);
  chips = (t3_mesh *)flush();
  chips->base.frustum_culled = false;
  chips->geometry->attributes[T3_ATTR_POSITION]->usage = T3_DYNAMIC_DRAW;
  chips->geometry->attributes[T3_ATTR_COLOR]->usage = T3_DYNAMIC_DRAW;
}
static void scatter(P right, P up) {
  unsigned saved = seed;
  t3_attribute *pos = chips->geometry->attributes[T3_ATTR_POSITION],
               *colors = chips->geometry->attributes[T3_ATTR_COLOR];
  P *v = pos->array;
  Tint *c = colors->array;
  int count = 0;
  for (int i = 0; i < FIELD; i++)
    for (int age = 0; age < TRAIL_TICKS; age++) {
      int tick = g.tick + g.fallTicks - age;
      t3_mesh *m = dust[i][age];
      m->base.visible = false;
      if ((!i && (g.freeride || g.sprint)) || (i > 1 && !g.cup) || tick <= 0 || tick > g.tick ||
          (i == 1 && cameraMode == HELMET))
        continue;
      ContactSample a = track[i][tick % TRAIL_TICKS];
      if (!a.force || fabsf(a.s - g.s) > 60)
        continue;
      seed = 0x76231u ^ (unsigned)tick * 2654435761u ^ (unsigned)i * 0xaf128fbu;
      float time = age / 60.f, fade = 1 - age / (float)TRAIL_TICKS;
      float angle = bearing(a.s), slope = incline(a.s);
      P normal = uphillNormal(a.s, slope);
      P start =
          add(ground(a.s, a.x), add(along(angle, -.46f * cosf(slope)), PT(0, .04f + .46f * sinf(slope), 0)));
      if (i == 1)
        start = add(ground(a.s, a.x), mul(normal, .035f));
      float light = cloudCover(start);
      float churn = a.smear * a.force;
      float spread = time * (.8f + a.force + .6f * churn);
      P center = add(start, add(lateral(angle, time * a.drift + spread * (rnd() - .5f)),
                                mul(normal, .055f + spread * (.48f + .6f * rnd()) + .17f * churn)));
      float size = (.16f + .19f * churn + spread * (1.7f + rnd())) * (.83f + .44f * a.force);
      m->base.visible = true;
      m->materials[0]->opacity = fminf(.47f, (.21f + .19f * churn) * a.force * fade * fade *
                                                 (.6f + .6f * rnd()) * (.54f + .46f * light));
      t3_object_set_position((t3_object *)m, center.x, center.y, center.z);
      t3_object_set_quaternion(
          (t3_object *)m,
          t3_quat_multiply(eye->base.quaternion, t3_quat_from_axis_angle(PT(0, 0, 1), rnd() * 6.28f + time)));
      t3_object_set_scale((t3_object *)m, size, size * .78f, size);
      for (int k = 0; k < 4; k++) {
        float lift = time * ((.55f + 1.28f * churn + 1.55f * rnd()) * (.76f + .6f * a.force) - 4.905f * time);
        float side = time * (a.drift + (rnd() - .5f) * (1.7f + 2 * a.force));
        float radius = (.003f + .012f * rnd()) * fade * (.62f + .54f * a.force + .62f * churn);
        float spin = 6.28f * rnd() + time * (15 + 25 * rnd());
        float shade = .48f + rnd();
        if (lift < 0)
          continue;
        P p = add(start, add(lateral(angle, side), mul(normal, lift)));
        P dx = mul(add(mul(right, cosf(spin)), mul(up, sinf(spin))), radius);
        P dy = mul(add(mul(up, cosf(spin)), mul(right, -sinf(spin))), radius * .74f);
        Tint tint = lit(daylight(t3_color_hex(route == ICEFALL ? 0xd7e6f3 : 0x805436), normal, light), shade);
        v[count] = add(p, dx);
        c[count++] = tint;
        v[count] = add(p, dy);
        c[count++] = lit(tint, 1.4f);
        v[count] = add(p, mul(add(dx, dy), -.78f));
        c[count++] = lit(tint, .34f);
      }
    }
  chips->geometry->draw_count = count;
  chips->base.visible = count > 0;
  pos->version++;
  colors->version++;
  seed = saved;
}
