// Loose chips kick off the outside wheels on the gravel shoulder.
// A few finer crumbs also come off the soft wheels during a slide.
enum { GRIT = 84 };
typedef struct {
  P p, velocity;
  float radius;
  int ticks;
  Tint colour;
} Chip;
static struct {
  t3_mesh *mesh;
  t3_attribute *points, *tints;
  Chip chips[GRIT];
  int count;
} grit;

static void buildGrit(void) {
  t3_geometry *geo = t3_geometry_new();
  t3_material *m = t3_mesh_basic_material_new(0xffffff);
  m->side = T3_DOUBLE_SIDE;
  m->vertex_colors = true;
  grit.points = t3_attribute_new(T3_FLOAT32, xyz, 3 * GRIT, 3);
  grit.tints = t3_attribute_new(T3_FLOAT32, rgb, 3 * GRIT, 3);
  t3_geometry_set_attribute(geo, T3_ATTR_POSITION, grit.points);
  t3_geometry_set_attribute(geo, T3_ATTR_COLOR, grit.tints);
  grit.points->usage = grit.tints->usage = T3_DYNAMIC_DRAW;
  grit.mesh = t3_mesh_new(geo, m);
  grit.mesh->base.frustum_culled = false;
  t3_object_add((t3_object *)world, grit.mesh);
  t3_release(grit.points);
  t3_release(grit.tints);
  t3_release(geo);
  t3_release(m);
  t3_release(grit.mesh);
}

static void advanceGrit(void) {
  int keep = 0;
  for (int i = 0; i < grit.count; i++) {
    Chip g = grit.chips[i];
    if (--g.ticks <= 0)
      continue;
    g.velocity.y -= 9.81f / 60;
    g.p = add(g.p, mul(g.velocity, 1.f / 60));
    float ground = surfaceHeight(-g.p.z, g.p.x - road(-g.p.z));
    if (g.p.y < ground) {
      if (g.velocity.y > -.82f)
        continue;
      g.p.y = ground;
      g.velocity.y *= -.34f;
      g.velocity.x *= .66f;
    }
    grit.chips[keep++] = g;
  }
  grit.count = keep;
}

static void scatter(const Race *r, P p, int wheel, float pressure, int rider) {
  bool blue = rider != 0;
  bool gravel = !blue && r->penalty > .037f && (r->x > 0) == (wheel & 1);
  float chance = gravel ? .35f + r->penalty : pressure * .346f;
  int t = r->ticks * 4 + wheel + rider * 717177;
  scatterDust(r, p, t, rider, pressure, gravel);
  if (grit.count == GRIT || .5f + .5f * rand2(t, 1) >= chance)
    return;
  float size = .0048f + .0029f * rand2(t, 2);
  float speed = .118f * (blue ? r->rivalSpeed : r->speed);
  float side = blue ? r->blue.hand : gravel ? copysignf(1, r->x) : copysignf(1, r->plant);
  P velocity = PT(rand2(t, 3) * 1.37f - side * 1.22f, 1.442f + rand2(t, 4) * .918f, -speed);
  Tint colour = t3_color_hex(gravel ? 0x987e66 : 0xddbfaa);
  grit.chips[grit.count++] = (Chip){.p = add(p, PT(0, .019f, 0)),
                                    .velocity = mul(velocity, gravel ? 1 : .766f),
                                    .radius = size * (gravel ? 1.87f : 1),
                                    .ticks = 15 + (int)(7 * rand2(t, 5)),
                                    .colour = lit(colour, .75f + rand2(t, 6) * .62f)};
}

static void drawGrit(void) {
  grit.mesh->base.visible = grit.count > 0;
  if (!grit.count)
    return;
  P *v = grit.points->array;
  Tint *c = grit.tints->array;
  for (int i = 0; i < grit.count; i++) {
    Chip g = grit.chips[i];
    float size = g.radius * fminf(1, g.ticks * .25f);
    float tilt = g.ticks * .491f + g.p.z;
    P u = mul(PT(cosf(tilt), sinf(tilt), .17f), size);
    P w = mul(PT(-sinf(tilt), cosf(tilt), 0), size);
    v[i * 3] = add(g.p, u);
    v[i * 3 + 1] = add(g.p, w);
    v[i * 3 + 2] = add(g.p, mul(add(u, w), -.84f));
    c[i * 3] = lit(g.colour, .56f);
    c[i * 3 + 1] = g.colour;
    c[i * 3 + 2] = lit(g.colour, 1.48f);
  }
  grit.mesh->geometry->draw_count = 3 * grit.count;
  grit.points->version++;
  grit.tints->version++;
}
