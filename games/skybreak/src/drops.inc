// Both tyre fans and white water use ballistic droplets. Project the
// length travelled in a short exposure into the camera plane, leaving
// a point for a drop moving directly toward the rider.
enum { DROPLETS = 4500 };
static t3_mesh *drops;
static void prepareDrops(void) {
  static const cw_surface_param inputs[] = {{"field", CW_SURFACE_TEXTURE}, {"light", CW_SURFACE_VEC2}};
  if (!cw_surface_register(&(cw_surface_desc){.name = "sbsplash", .params = inputs, .param_count = 2}))
    CW_FATAL("Cannot register spray");
}
static void releaseDrops(void) {
  if (drops)
    cw_surface_remove(drops->materials[0], "sbsplash");
  drops = NULL;
}
static void buildDrops(void) {
  t3_material *m = t3_mesh_lambert_material_new(0xffffff);
  m->side = T3_DOUBLE_SIDE;
  m->transparent = true;
  coatGround(m);
  m->depth_write = m->fog = false;
  if (!cw_surface_apply(m, "sbsplash"))
    CW_FATAL("Cannot apply spray");
  cw_surface_set_texture(m, "sbsplash", "field", soilNoise);
  t3_geometry *geo = t3_geometry_new();
  for (int i = 0; i < 3; i++) {
    t3_attribute *a = t3_attribute_new(T3_FLOAT32, NULL, 6 * DROPLETS, i ? 4 : 3);
    a->usage = T3_DYNAMIC_DRAW;
    if (i)
      t3_geometry_set_named_attribute(geo, i == 1 ? "droplet" : "kernel", a);
    else
      t3_geometry_set_attribute(geo, T3_ATTR_POSITION, a);
    t3_release(a);
  }
  drops = t3_mesh_new(geo, m);
  drops->base.frustum_culled = false;
  drops->base.visible = false;
  drops->base.render_order = 2;
  t3_object_add((t3_object *)world, drops);
  t3_release(geo);
  t3_release(m);
  t3_release(drops);
}
typedef struct {
  P right, up, *point;
  t3_vec4 *color, *screen;
  int count;
} Spindrift;
static void waterDrop(Spindrift *spray, P site, P speed, float age, float size, float alpha, Tint tint,
                      bool mist) {
  float noise = rnd();
  if (alpha < .004f || spray->count >= DROPLETS * 6)
    return;
  float drag = mist ? 3.46f : 1.14f;
  float still = expf(-drag * age);
  float time = (1 - still) / drag;
  P center = add(site, mul(speed, time));
  center.y -= (mist ? 2.8f : 9.81f) * (age - time) / drag;
  P view = t3_vec3_sub(center, eye->base.position);
  float d = sqrtf(dot(view, view));
  alpha *= turnProgress((d - .061f) * 3.2f);
  float footprint = fmaxf(size, .00057f * d);
  if (!mist)
    alpha *= fminf(1, 1.48f * size / footprint);
  P velocity = add(mul(speed, still), PT(0, -9.81f * time, 0));
  float x = dot(velocity, spray->right), y = dot(velocity, spray->up);
  float span = sqrtf(x * x + y * y);
  P a = spray->right, b = spray->up;
  if (!mist && span > .023f) {
    a = add(mul(spray->right, y / span), mul(spray->up, -x / span));
    b = add(mul(spray->right, x / span), mul(spray->up, y / span));
  }
  a = mul(a, footprint);
  b = mul(b, footprint + (mist ? 0 : .00216f * span));
  for (int j = 0; j < 6; ++j) {
    float u = j == 1 || j == 4 || j == 5 ? 1 : -1;
    float v = j == 2 || j == 3 || j == 5 ? 1 : -1;
    int i = spray->count++;
    spray->point[i] = add(center, add(mul(a, u), mul(b, v)));
    spray->color[i] = (t3_vec4){tint.r, tint.g, tint.b, alpha};
    spray->screen[i] = (t3_vec4){u, v, mist, noise};
  }
}
static Tint bubbleTint(P p) {
  float light = (.17f + .37f * fmaxf(0, day.direction.y)) * cloudCover(p);
  return irradiance((Tint){.86f, .96f, 1.09f}, light, .96f);
}
static void spokes(Spindrift *spray) {
  // A lifted wheel displaces no water. A hard landing throws a larger
  // crown, split by the tyre, before the smaller droplets begin to fall.
  for (int i = 0; i < FIELD; i++) {
    int rider = i == 0 ? 1 : i == 1 ? 0 : i;
    for (int age = 0; age < TRAIL_TICKS; ++age) {
      int tick = g.tick + g.fallTicks - age;
      if (tick <= 0 || tick > g.tick)
        continue;
      ContactSample a = track[rider][tick % TRAIL_TICKS];
      for (int front = 0; front < 2; ++front) {
        Pierce touch = a.wheel[front];
        if (touch.load < .015f)
          continue;
        seed = 0xb3df2271u ^ tick * 0xa1c6a39u ^ rider * 0xea5099u ^ front * 0x984e3cdu;
        float fade = turnProgress(1 - age / (float)TRAIL_TICKS);
        P hit = waterPoint(touch.x, touch.z, fordStage(touch.x));
        Tint tint = bubbleTint(hit);
        int count = rider == 1 ? 108 : 65;
        for (int j = 0; j < count; ++j) {
          float h = rnd(), side = rnd() < .5f ? 1 : -1;
          float lag = (age + rnd()) / 60.f;
          float along = (front ? 12.4f : 5.4f) * rnd() - 2.65f;
          float across = side * (1.9f + 5.6f * rnd()) * (1.22f - .51f * h);
          float lift = .61f + 5.52f * h * h;
          P v = add(mul(springBank, across + a.drift - 1.2f), mul(springRun, along));
          v.y = lift;
          P spot = add(hit, mul(springRun, -.31f * (lag * 60 - age)));
          float size = .0018f + .0094f * rnd() * rnd();
          bool vapour = j % 7 == 0;
          waterDrop(spray, spot, mul(v, touch.load), lag, vapour ? .051f + lag * .257f : size,
                    fade * touch.load * (vapour ? .085f : .73f), lit(tint, .69f + .76f * rnd()), vapour);
        }
      }
    }
  }
}
static void sprayMist(Spindrift *spray) {
  float time = (g.tick + g.fallTicks + titleTicks) / 60.f;
  for (int i = 0; i < 2349; i++) {
    seed = 0xd99392efu ^ (i + 1) * 0xd7ed508bu;
    float u = rnd(), x, wind;
    if (i >= 1847) {
      // Each tongue carries a fan of fine spray into the pool below it.
      Spill b = spills[i % SPILLS];
      float t = b.time * u;
      float v = 2 * rnd() - 1;
      x = b.lip - b.speed * t;
      float z = runnel(b.lip) + b.side + b.drift * t + b.width * v * (1 + .54f * u);
      float y = fordStage(b.lip) - .037f - b.descent * t - 4.905f * t * t;
      P v0 = add(mul(springBank, -b.speed + 1.19f * (rnd() - .56f)), mul(springRun, b.drift + 1.62f * v));
      v0.y = -b.descent - 9.81f * t + .21f + 1.04f * rnd();
      float life = .143f + .171f * rnd(), age = fmodf(time + 7 * rnd(), life);
      float f = age / life;
      P root = waterPoint(x, z, y);
      waterDrop(spray, root, v0, age, .002f + .008f * rnd(), 2.13f * f * (1 - f), bubbleTint(root), false);
      continue;
    } else if (i < 560) {
      // Water piling up on the sills above the crossing.
      x = i < 163 ? 4.86f + .81f * u : 1.53f + 1.12f * u;
      wind = -.28f - 1.83f * rnd();
    } else if (i < 1304) {
      // The falling sheet blows apart into a veil over the cliff.
      x = -2.4f - 5.88f * u;
      wind = -6.1f - 2.84f * rnd();
    } else {
      x = -9.48f - 25.7f * u * (.31f + .69f * u);
      wind = -1.64f - 5.26f * rnd();
    }
    float w = fordWidth(x);
    float z = runnel(x) + w * (2 * rnd() - 1);
    bool mist = i % (x < -9 ? 3 : 8) == 0;
    float life = (.23f + .42f * rnd()) * (x < -9 ? 1.53f : 1);
    float age = fmodf(time + 12 * rnd(), life);
    float a = age / life;
    float intensity = 4 * a * (1 - a);
    float y = fordStage(x);
    float launch = (.29f + 1.76f * rnd()) * (x < -9 ? 2.12f : 1);
    if (x < -2.8f && x > -9.6f)
      launch += wind * fordGradient(x);
    P root = waterPoint(x, z, y);
    P velocity = add(mul(springBank, wind), mul(springRun, (rnd() - .46f) * (x < -9 ? 5.16f : 1.91f)));
    velocity.y = launch;
    float scale = x < -9 ? (mist ? 3.47f : 3.79f) : x < -2.8f ? 1.69f : 1;
    if (x < -9 && mist)
      intensity *= .24f + .49f * u;
    float radius = mist ? .084f + .18f * a : .002f + .0086f * rnd();
    Tint light = bubbleTint(root);
    waterDrop(spray, root, velocity, age, radius * scale, intensity * (mist ? .042f : .56f), light, mist);
  }
}
static void moveDrops(P right, P up) {
  if (!drops)
    return;
  drops->base.visible = g.s > 38 && g.s < springStation + 17;
  if (!drops->base.visible)
    return;
  unsigned saved = seed;
  t3_geometry *geo = drops->geometry;
  t3_attribute *vertex = geo->attributes[T3_ATTR_POSITION],
               *tint = t3_geometry_get_named_attribute(geo, "droplet"),
               *radial = t3_geometry_get_named_attribute(geo, "kernel");
  Spindrift cloud = {right, up, vertex->array, tint->array, radial->array, 0};
  cw_surface_set(drops->materials[0], "sbsplash", "light",
                 (float[]){dot(day.direction, right), dot(day.direction, up)}, 2);
  sprayMist(&cloud);
  spokes(&cloud);
  geo->draw_count = cloud.count;
  vertex->version++;
  tint->version++;
  radial->version++;
  seed = saved;
}
