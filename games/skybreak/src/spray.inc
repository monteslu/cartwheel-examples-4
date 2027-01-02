// Keep contact samples in course coordinates so the trail persists in the
// world after a turn or takeoff. Record at simulation rate, even on slow frames.
enum { TRAIL_TICKS = 30, FRAGMENTS = 9 };
typedef struct {
  float x, z, load;
} Pierce;
typedef struct {
  float s, x, force, drift, smear, speed;
  Pierce wheel[2];
} ContactSample;
static ContactSample track[FIELD][TRAIL_TICKS];
static Petals clipped[FIELD][TRAIL_TICKS];
static t3_mesh *dust[FIELD][TRAIL_TICKS], *chips;
static float rivalLine(float t, float s) { return riderLine(&g, t, s); }
static WheelTrack tyreMarks[FIELD];
static int racers(void) { return g.cup || g.four.active ? OPPONENTS : 1; }
static float station(int i) {
  return g.four.active ? g.four.rider[i].s : i ? g.pack[i].s : g.rival;
}
static float lateralLine(int i) {
  return g.four.active ? g.four.rider[i].line : i ? g.pack[i].x : rivalLine(g.rival, g.s);
}
static int model(int i) { return i ? i + 1 : 0; }
static void seedTracks(void) {
  memset(track, 0, sizeof track);
  for (int i = 0; i < FIELD; ++i)
    tyreMarks[i].first = tyreMarks[i].stop = 0;
  for (int i = 0; i < racers(); i++) {
    float x = lateralLine(i), s = station(i);
    track[model(i)][g.tick % TRAIL_TICKS] = (ContactSample){.s = s, .x = x};
  }
}
// Save both axles as they were at contact. Reconstructing the front
// from the current steering angle would move spray when looking back
// or rewinding out of a manual.
static Pierce streamContact(float s, float x, float amount) {
  if (!atFord(s) || amount <= 0)
    return (Pierce){0};
  P point = ground(s, x);
  float load = amount * turnProgress((.032f - fordMargin(point)) * 4.28f);
  P at = t3_vec3_sub(point, springOrigin);
  return (Pierce){dot(at, springBank), dot(at, springRun), load};
}
// At the ford Pierce stores the two coordinates on the water plane.
// On the wet descent it stores a point on the curved trail instead.
static Pierce rutContact(float s, float x, float load) { return (Pierce){x, s, load * rainWater(s, x)}; }
static void recordTrail(bool braking, bool landed) {
  int j = g.tick % TRAIL_TICKS;
  for (int rider = 0; rider < racers(); rider++) {
    int id = model(rider);
    ContactSample last = track[id][(j + TRAIL_TICKS - 1) % TRAIL_TICKS];
    if (g.tick == 1 && !g.cup && !g.river.active && !g.trap.id)
      last = (ContactSample){.s = 6.5f, .x = rivalLine(6.5f, 0)};
    float line = lateralLine(rider), now = station(rider);
    const Wheels *w = g.four.active ? &g.four.rider[rider].bike : &g.guide;
    float flight = g.trail ? (w->airTicks ? 0 : 4) : rivalAir(g.route, now);
    float impact = fmaxf(0, 1 - 3 * fabsf(flight - 1));
    float amount = fabsf(flight) < 1 || now <= last.s ? 0 : .56f + 1.58f * impact;
    track[id][j] = (ContactSample){.s = now, .x = line, .force = amount};
    float here = wheelDistance(now), before = wheelDistance(last.s);
    float slip = fminf(.83f, fmaxf(0, fabsf(last.x - line) / fmaxf(.08f, here - before) - .09f));
    layTrack(&tyreMarks[id], before - .433f, here - .433f, last.x, line, last.force, amount, slip, slip);
    if (g.river.rain && amount > 0) {
      float stride = fmaxf(1, wheelDistance(now + .5f) - wheelDistance(now - .5f));
      track[id][j].speed = g.guide.speed;
      track[id][j].wheel[0] = rutContact(now - .433f / stride, line, 1);
      track[id][j].wheel[1] = rutContact(now + .799f / stride, line, 1);
    } else if (atFord(now) && amount > 0 && !(g.freeride || g.sprint)) {
      float stride = fmaxf(1, wheelDistance(now + .5f) - wheelDistance(now - .5f));
      track[id][j].wheel[0] = streamContact(now - .433f / stride, line, 1);
      track[id][j].wheel[1] = streamContact(now + .799f / stride, line, .93f);
    }
  }
  float slip = fminf(1, fabsf(g.slide) * .27f);
  float weight = .38f + slip * .56f + .63f * braking + 1.7f * landed;
  float edge = g.rim.metres ? .23f + .56f * (1 - g.rim.nearest / EDGE_WIDTH) : 0;
  weight += edge;
  float speed = g.trail ? g.bike.speed : g.speed;
  float force = g.height || g.phase == FALL ? 0 : weight * fminf(1, speed * .084f);
  // Rear contact moves out under the frame as it pivots about the fork.
  float yaw = wheelYaw();
  float rear = 1.232f * cosf(yaw + .61f * g.drift) - .799f * cosf(yaw);
  float stride = fmaxf(1, wheelDistance(g.s + .5f) - wheelDistance(g.s - .5f));
  float x = g.x - 1.232f * sinf(yaw + .61f * g.drift) + .799f * sinf(yaw);
  ContactSample *tyres = &track[1][j];
  *tyres = (ContactSample){.s = g.s - rear / stride,
                           .x = x,
                           .force = force,
                           .drift = -.47f * g.slide - 1.5f * g.drift - 1.84f * edge * bankSide(route),
                           .smear = fmaxf(edge, fmaxf(fabsf(g.drift), g.sideways / 42.f))};
  ContactSample prev = track[1][(j + TRAIL_TICKS - 1) % TRAIL_TICKS];
  layTrack(&tyreMarks[1], wheelDistance(prev.s), wheelDistance(tyres->s), prev.x, x, prev.force,
           force, prev.smear, tyres->smear);
  if (g.river.rain && force > 0) {
    tyres->speed = speed;
    tyres->wheel[0] = rutContact(tyres->s, x, 1 + .42f * landed);
    tyres->wheel[1] = rutContact(g.s + .799f * cosf(yaw) / stride, g.x + .799f * sinf(yaw),
                                 1 - turnProgress(g.frontLift / .16f));
  } else if (atFord(g.s) && force > 0) {
    float load = turnProgress(speed / 16);
    tyres->wheel[0] = streamContact(tyres->s, x, load * (1 + .37f * landed));
    tyres->wheel[1] = streamContact(g.s + .799f * cosf(yaw) / stride, g.x + .799f * sinf(yaw),
                                    load * (1 - turnProgress(g.frontLift / .16f)));
  }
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
  for (int j = 0; j < FIELD * TRAIL_TICKS * FRAGMENTS; j++)
    tri(PT(0, 0, 0), PT(0, 0, 0), PT(0, 0, 0), WHITE);
  chips = (t3_mesh *)flush();
  chips->base.frustum_culled = false;
  chips->geometry->attributes[T3_ATTR_POSITION]->usage = T3_DYNAMIC_DRAW;
  chips->geometry->attributes[T3_ATTR_COLOR]->usage = T3_DYNAMIC_DRAW;
}
// The tyre cuts grass, scatters gravel or breaks up snow according to
// its own track, including the second ribbon below the Crownline fork.
static float sodAt(float s, float x) {
  if (bareRock())
    return 0;
  int side = x < 0 ? -1 : 1;
  if (openSlope && ridgeMeadow(s) > 0)
    return turnProgress(.31f + 3.21f * meadowGap(meadowTrail(s), x));
  float edge = fabsf(x) - margin(s, side);
  if (route == CROWNLINE && x < 0) {
    float split = wornLine(s);
    edge = fminf(edge, fabsf(x - split) - branchWidth(s) * turnProgress(-2 * split));
  }
  return turnProgress(.38f + 2.95f * edge + .28f * regrowth(s, side));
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
      if ((!i && (g.freeride || g.sprint)) || (i > 1 && racers() == 1) || tick <= 0 || tick > g.tick ||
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
      if (atFord(a.s) && wetStone(a.s, start) > .61f)
        continue;
      float grass = sodAt(a.s, a.x);
      float churn = a.smear * a.force;
      float room = downhillEdge(route, a.s) + bankSide(route) * a.x;
      // The wheel shreds turf on the shoulder. Loose dry silt stays
      // aloft longer and broadens into a thin wake in the air.
      float soil = 1.f - .72f * grass;
      float spread = time * (.8f + a.force + .6f * churn);
      P center = add(start, add(lateral(angle, time * a.drift + spread * (rnd() - .5f)),
                                mul(normal, .055f + spread * (.48f + .6f * rnd()) + .17f * churn)));
      float size = (.13f + .15f * churn + spread * (1.26f + rnd())) * (.84f + .35f * a.force);
      m->base.visible = !g.river.rain;
      m->materials[0]->opacity = fminf(.47f, soil * (.19f + .12f * churn) * a.force * fade * fade *
                                                 (.6f + .6f * rnd()) * (.54f + .46f * light));
      t3_object_set_position((t3_object *)m, center.x, center.y, center.z);
      t3_object_set_quaternion(
          (t3_object *)m,
          t3_quat_multiply(eye->base.quaternion, t3_quat_from_axis_angle(PT(0, 0, 1), rnd() * 6.28f + time)));
      t3_object_set_scale((t3_object *)m, size, size * (.55f + rnd() * .42f), size);
      int countHere = 2 + (int)(rnd() * fminf(FRAGMENTS - 1, 1.f + 3.94f * churn + .94f * a.force));
      Petals cut = clipped[i][g.tick - tick];
      int petals = cut.kind ? (int)fminf(4, 1.85f + cut.force * 1.7f) : 0;
      if (petals > countHere)
        countHere = petals;
      for (int k = 0; k < countHere; k++) {
        bool petal = k < petals;
        bool leaf = rnd() < .77f * grass || petal;
        float strength = (.72f + .51f * a.force);
        float upSpeed = (.61f + .87f * churn + 1.85f * rnd()) * strength;
        float sideSpeed = a.drift + (rnd() - .5f) * (2.1f + 2.56f * a.force);
        float trailSpeed = (rnd() - .74f) * (2.2f + 2.68f * a.force);
        float radius = (.004f + .012f * rnd()) * fade * (.73f + .48f * a.force + .38f * churn);
        float spin = 6.28f * rnd() + time * (15 + 25 * rnd());
        float shade = .45f + 1.02f * rnd();
        float curl = cosf(6.28f * rnd() + time * (16 + 15 * rnd()));
        unsigned mineral = rnd() < .71f ? 0x653b20 : 0xc89d75;
        unsigned straw = rnd() < .68f ? 0x86a738 : 0xd2b85c;
        // Consume all random values before culling. Each fragment
        // keeps its own colour, spin and path for its entire flight.
        float drag = petal ? 6.8f : 3.4f;
        float travel = leaf ? (1 - expf(-drag * time)) / drag : time;
        float gravity = leaf ? (time - travel) * 9.81f / drag : 4.905f * time * time;
        if (petal) {
          upSpeed += 1.17f;
          sideSpeed += .82f * sinf(spin * .53f);
          radius = .012f * (.87f + .25f * curl) * turnProgress(1.95f * fade - .48f);
        }
        // Over the drop there is no continuation of the trail plane.
        // Keep following loose stones as they arc below the lip.
        bool over = room + bankSide(route) * sideSpeed * travel < 0;
        float lift = petal ? .43f * cut.height : 0;
        if (!over && gravity * normal.y > .03f + lift + travel * upSpeed)
          continue;
        P downhill = add(along(angle, cosf(slope)), PT(0, -sinf(slope), 0));
        P launch = add(lateral(angle, sideSpeed), add(mul(normal, upSpeed), mul(downhill, trailSpeed)));
        P p = add(start, mul(launch, travel));
        p.y += lift - gravity;
        P dx = mul(add(mul(right, cosf(spin)), mul(up, sinf(spin))), radius * (leaf ? 1.55f : 1));
        P dy = mul(add(mul(up, cosf(spin)), mul(right, -sinf(spin))), radius *
                                                                          (petal  ? .78f
                                                                           : leaf ? .21f
                                                                                  : .88f) *
                                                                          (.31f + .69f * fabsf(curl)));
        unsigned hue = route == ICEFALL ? 0xd7e6f3 : leaf ? straw : mineral;
        if (petal) {
          hue = cut.kind == DAISY ? 0xfffaed : cut.kind == BUTTERCUP ? 0xffcc26 : 0x878aff;
          shade = .79f + .41f * shade;
        }
        Tint tint = lit(daylight(t3_color_hex(hue), normal, light), shade);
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
