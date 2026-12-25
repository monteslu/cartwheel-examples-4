// Static batches use the course coordinate system (forward is -Z).
#include "cartwheel/platform.h"
#include "cartwheel/render3d.h"
#include "cartwheel/resource.h"
#include "three.h"
typedef t3_vec3 P;
typedef t3_color Tint;
#define PT(x, y, z) ((P){x, y, z})
#define WHITE t3_color_hex(0xffffff)
static P add(P a, P b) { return PT(a.x + b.x, a.y + b.y, a.z + b.z); }
static P mul(P a, float k) { return PT(a.x * k, a.y * k, a.z * k); }
static P cross(P a, P b) { return PT(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static P unit(P a) { return mul(a, 1 / sqrtf(a.x * a.x + a.y * a.y + a.z * a.z)); }
static Tint lit(Tint a, float k) { return (Tint){a.r * k, a.g * k, a.b * k}; }
static unsigned seed;
static float rnd(void) {
  seed ^= seed << 13;
  seed ^= seed >> 17;
  seed ^= seed << 5;
  return (seed >> 8) / 16777216.f;
}
static t3_renderer *render;
static t3_camera *eye;
static t3_scene *world;
static t3_object *parent, *sky, *cars[CARS];
enum { VISTA, GRASS, ROAD, PINE, SUIT, PLAIN, MAXV = 60000 };
static cw_res surface[PLAIN];
static float opacity = 1;
static int n, tex;
static P xyz[MAXV];
static Tint rgb[MAXV];
static t3_vec2 uv[MAXV];
static t3_object *flush(void) {
  if (!n)
    return NULL;
  t3_geometry *geo = t3_geometry_new();
  t3_material *mat = t3_mesh_basic_material_new(0xffffff);
  t3_attribute *a = t3_attribute_new(T3_FLOAT32, xyz, n, 3);
  t3_geometry_set_attribute(geo, T3_ATTR_POSITION, a);
  t3_release(a);
  a = t3_attribute_new(T3_FLOAT32, rgb, n, 3);
  t3_geometry_set_attribute(geo, T3_ATTR_COLOR, a);
  t3_release(a);
  if (tex != PLAIN) {
    a = t3_attribute_new(T3_FLOAT32, uv, n, 2);
    t3_geometry_set_attribute(geo, T3_ATTR_UV, a);
    t3_release(a);
    t3_material_set_map(mat, cw_res_texture(surface[tex]));
  }
  if (tex == PINE)
    mat->alpha_test = .38f;
  if (opacity < 1) {
    mat->transparent = true;
    mat->opacity = opacity;
    mat->depth_write = false;
  }
  mat->fog = tex != VISTA;
  mat->vertex_colors = true;
  mat->side = T3_DOUBLE_SIDE;
  t3_mesh *mesh = t3_mesh_new(geo, mat);
  t3_object_add(parent, mesh);
  t3_release(mesh);
  t3_release(mat);
  t3_release(geo);
  n = 0;
  return (t3_object *)mesh;
}
static void material(int i) {
  flush();
  tex = i;
}
static void vertex(P p, Tint c, float u, float v) {
  if (n == MAXV)
    flush();
  xyz[n] = p;
  rgb[n] = c;
  uv[n++] = (t3_vec2){u, v};
}
static void tri(P a, P b, P c, Tint t) {
  vertex(a, t, 0, 0);
  vertex(b, t, 1, 0);
  vertex(c, t, .5f, 1);
}
static void panel(P a, P b, P c, P d, Tint t) {
  vertex(a, t, 0, 0);
  vertex(b, t, 1, 0);
  vertex(c, t, 1, 1);
  vertex(c, t, 1, 1);
  vertex(d, t, 0, 1);
  vertex(a, t, 0, 0);
}
static void rod(P a, P b, float base, float top, unsigned col, int sides) {
  P w = unit(add(b, mul(a, -1))), u = unit(cross(w, fabsf(w.y) < .9f ? PT(0, 1, 0) : PT(1, 0, 0))),
    v = cross(w, u), q = u;
  for (int i = 1; i <= sides; i++) {
    float theta = i * 6.2831853f / sides;
    P m = add(mul(u, cosf(theta)), mul(v, sinf(theta)));
    Tint c = lit(t3_color_hex(col), .58f + .36f * m.y - .29f * m.x + .13f * m.z);
    P l = add(a, mul(q, base)), r = add(a, mul(m, base)), h = add(b, mul(m, top)), j = add(b, mul(q, top));
    panel(l, r, h, j, c);
    if (top > 0)
      tri(j, h, b, c);
    if (base > 0)
      tri(r, l, a, c);
    q = m;
  }
}
static void pine(P base, float size) {
  int tree = (int)(3 * rnd());
  float l = tree / 3.f + .003f, r = l + .327f;
  float angle = rnd() * .8f - .4f;
  float spread = size * (.17f + .10f * rnd());
  float light = .77f + .54f * rnd();
  for (int j = 0; j < 2; j++, angle += 1.57f) {
    P v = PT(cosf(angle) * spread, 0, sinf(angle) * spread);
    P a = add(base, v), b = add(base, mul(v, -1)), h = PT(size * (rnd() - .5f) * .1f, size, 0);
    Tint c = lit(t3_color_hex(0xffc48f), light), d = lit(t3_color_hex(0xb7ceaf), light * .56f);
    vertex(a, d, l, .998f);
    vertex(b, d, r, .998f);
    vertex(add(a, h), c, l, .002f);
    vertex(add(a, h), c, l, .002f);
    vertex(add(b, h), c, r, .002f);
    vertex(b, d, r, .998f);
  }
}
static void shadow(float x, float z, float w, float d) {
  for (int i = 0; i < 24; i++) {
    float a = .2617994f * i, b = a + .2617994f;
    tri(PT(x, .004f, z), PT(x + w * cosf(a), .004f, z + d * sinf(a)),
        PT(x + w * cosf(b), .004f, z + d * sinf(b)), t3_color_hex(0x302932));
  }
}
#include "skater.inc"
static P at(float s, float x, float h) { return PT(road(s) + x, grade(s) + h, -s); }
static void groundPoint(float s, float x) {
  float distance = fmaxf(0, fabsf(x) - 4.3f);
  float y = distance * (x > 0 ? -1.66f : .52f + .22f * cosf(s * .12f + x * .5f) + .18f * sinf(s * .31f));
  float u = s + x * .77f;
  float light = .81f + .15f * cosf(.058f * u) + .065f * sinf(.41f * u);
  if (tex == ROAD) {
    float verge = cosf(.074f * s) + .42f * sinf(.51f * s) + .24f * sinf(2 * s);
    light *= 1 - .35f * fmaxf(0, fminf(1, verge - x * .42f - .66f));
    light *= 1 - .25f * powf(cosf(x * 1.51f), 6);
    vertex(at(s, x, 0), lit(t3_color_hex(0xffe5db), light), x * .129f + s * .013f,
           s * .135f + .041f * x + .12f * sinf(s * .043f));
  } else {
    vertex(at(s, x, y), lit(t3_color_hex(0xffbd69), light), x * .14f + s * .018f, s * .102f + .03f * x);
  }
}
static void groundStrip(float s, float x, float b) {
  groundPoint(s, x);
  groundPoint(s, b);
  groundPoint(s + 1, b);
  groundPoint(s, x);
  groundPoint(s + 1, b);
  groundPoint(s + 1, x);
}
static void stripe(float s, float x, float h, float w, unsigned c) {
  panel(at(s, x, h), at(s, x + w, h), at(s + 1, x + w, h), at(s + 1, x, h), t3_color_hex(c));
}
enum { FIRST = -40, SECTION = 40, COUNT = (FINISH + 90 - FIRST + SECTION - 1) / SECTION };
static t3_object *sections[COUNT];
static void course(void) {
  seed = 274;
  for (int part = 0; part < COUNT; part++) {
    int m = FIRST + part * SECTION;
    parent = sections[part] = mount((t3_object *)world, 0, 0, 0);
    material(ROAD);
    for (int i = m; i < m + SECTION; i++)
      for (int j = -5; j < 5; j++)
        groundStrip(i, j * .86f, (j + 1) * .86f);
    material(GRASS);
    for (int i = m; i < m + SECTION; i++) {
      for (int j = 0; j < 9; j++)
        groundStrip(i, -4.3f - j * 2, -6.3f - j * 2);
      groundStrip(i, 4.3f, 14);
      groundStrip(i, 14, 48);
    }
    material(PLAIN);
    for (int i = m; i < m + SECTION; i++) {
      stripe(i, -3.99f, .006f, .1f, 0xffefd1);
      stripe(i, 3.89f, .006f, .1f, 0xffefd1);
      if (i % 10 < 4)
        stripe(i, -.069f, .006f, .138f, 0xffc04c);
      if (sinf(i * .019f + .7f) > .31f) {
        panel(at(i, 4.25f, .43f), at(i, 4.25f, .61f), at(i + 1, 4.25f, .61f), at(i + 1, 4.25f, .43f),
              t3_color_hex(0x7c6862));
        stripe(i, 4.18f, .61f, .12f, 0xf5c48c);
        if (i % 4 == 0)
          rod(at(i, 4.29f, -.05f), at(i, 4.29f, .59f), .065f, .065f, 0xbfb4a1, 4);
      }
      if (i == FINISH) {
        for (int k = -8; k < 8; k++)
          stripe(i, .5f * k, .012f, .5f, k % 2 ? 0xffeac8 : 0x212028);
        for (int k = -1; k <= 1; k += 2)
          rod(at(i, 4 * k, 0), at(i, 4 * k, 5.4f), .09f, .09f, 0xb62319, 7);
        panel(at(i, -4, 4.2f), at(i, 4, 4.2f), at(i, 4, 5.45f), at(i, -4, 5.45f), t3_color_hex(0xff5727));
      }
    }
    material(PINE);
    for (int i = 0; i < 23; i++) {
      float s = m + rnd() * 40, d = rnd() * 11;
      pine(at(s, -5 - d, -.56f + .25f * d), 5 + rnd() * 13);
    }
    flush();
  }
}
static void block(float x, float y, float z, float w, float h, float d, unsigned col) {
  P a = PT(x - w, y - h, z - d), b = PT(x + w, y - h, z - d), c = PT(x + w, y - h, z + d),
    e = PT(x - w, y - h, z + d), u = PT(0, 2 * h, 0);
  Tint t = t3_color_hex(col);
  panel(a, b, add(b, u), add(a, u), t);
  panel(b, c, add(c, u), add(b, u), lit(t, .69f));
  panel(c, e, add(e, u), add(c, u), lit(t, .46f));
  panel(e, a, add(a, u), add(e, u), lit(t, .51f));
  panel(add(a, u), add(b, u), add(c, u), add(e, u), t);
}
// Fit a tapered cabin to a beltline, with side glass, pillars and a raked windscreen.
static void cabin(float low, float high, float w, float u, float rear, float front, float back, float nose,
                  unsigned paint) {
  P a = PT(-w, low, front), b = PT(w, low, front), c = PT(w, low, rear), d = PT(-w, low, rear);
  P e = PT(-u, high, nose), f = PT(u, high, nose), g0 = PT(u, high, back), h = PT(-u, high, back);
  Tint t = t3_color_hex(paint);
  panel(a, b, f, e, t);
  panel(b, c, g0, f, lit(t, .68f));
  panel(c, d, h, g0, lit(t, .48f));
  panel(d, a, e, h, lit(t, .78f));
  panel(e, f, g0, h, lit(t, 1.31f));
}
static void sedan(int i) {
  parent = cars[i] = mount((t3_object *)world, 0, 0, 0);
  unsigned color = ((unsigned[]){0xcd4125, 0xf6e5bd, 0x277178, 0x8f2638, 0xd89833, 0x193857, 0x849999})[i];
  material(PLAIN);
  shadow(.30f, -.32f, 1.38f, 2.48f);
  block(0, .478f, 0, .91f, .252f, 2.1f, color);
  cabin(.73f, .89f, .91f, .862f, -2.1f, 2.1f, -1.92f, 1.37f, color);
  float roof = (i % 3 == 1 ? 1.49f : 1.38f);
  cabin(.882f, roof, .846f, .711f, -1.63f, 1.09f, -1.11f, .414f, 0x42374a);
  cabin(roof, roof + .052f, .733f, .67f, -1.154f, .46f, -1.09f, .363f, color);

  block(0, .43f, 2.13f, .90f, .086f, .056f, 0x241d24);
  block(0, .677f, 2.116f, .4f, .11f, .024f, 0x261e2a);
  block(0, .46f, 2.2f, .22f, .071f, .02f, 0xfde3ad);
  for (int k = -1; k <= 1; k += 2) {
    block(k * .663f, .686f, 2.125f, .20f, .085f, .034f, 0xfff0cc);
    block(k * .937f, .956f, .69f, .132f, .065f, .074f, color);
    block(.914f * k, .55f, 0, .009f, .029f, 2.065f, 0x27212b);
    block(.916f * k, .705f, -.21f, .011f, .022f, .122f, 0xfed099);
    rod(PT(.846f * k, .887f, -.38f), PT(.721f * k, roof, -.38f), .034f, .034f, 0x211e26, 6);
    for (int j = -1; j <= 1; j += 2) {
      rod(PT(.80f * k, .33f, j * 1.34f), PT(.953f * k, .33f, j * 1.34f), .33f, .33f, 0x221f24, 18);
      rod(PT(.955f * k, .33f, j * 1.34f), PT(.97f * k, .33f, j * 1.34f), .19f, .19f, 0xaaa299, 18);
      rod(PT(.846f * k, .88f, j > 0 ? 1.09f : -1.63f), PT(.715f * k, roof, j > 0 ? .414f : -1.11f), .051f,
          .042f, color, 7);
      rod(PT(.971f * k, .33f, j * 1.34f), PT(.978f * k, .33f, j * 1.34f), .093f, .093f, 0x372e38, 14);
    }
  }
  flush();
}
static void place(t3_object *o, float s, float x, float angle) {
  P p = at(s, x, .015f);
  t3_object_set_position(o, p.x, p.y, p.z);
  t3_quat q = t3_quat_from_axis_angle(PT(1, 0, 0), .5f * (grade(s + 1) - grade(s - 1)));
  t3_object_set_quaternion(o, t3_quat_multiply(q, t3_quat_from_axis_angle(PT(0, 1, 0), -heading(s) + angle)));
}
// Pick a passing line before the opposing car reaches the rival.
static float passingLine(void) {
  float x = .8f * sinf(g.rival * .057f) - 1.03f;
  for (int i = 0; i < CARS; i++) {
    float gap = fabsf(traffic(i, g.ticks) - g.rival);
    float u = fmaxf(0, fminf(1, (45 - gap) / 36));
    x += (-.5f * lane(i) - x) * u * u * (3 - 2 * u);
  }
  return x;
}
static void view(void) {
  int w, h;
  cw_drawable_size(&w, &h);
  if (!render) {
    render = cw_render3d_window_renderer(w, h);
    eye = t3_perspective_camera_new(59, 1920.f / 1080, .06f, 4000);
    const char *names[] = {"coast.png", "meadow.png", "road.png", "pine.png", "cyclist.png"};
    kit = cw_res_load("skate.bin", CW_RES_BINARY);
    for (int i = 0; i < PLAIN; i++) {
      cw_res_texture_set_srgb(names[i], true);
      surface[i] = cw_res_load(names[i], CW_RES_TEXTURE);
    }
    world = t3_scene_new();
    world->fog = t3_fog_linear(0xa96c57, 44, 294);
    parent = (t3_object *)world;
    material(VISTA);
    panel(PT(-3560, 2710, -2000), PT(3560, 2710, -2000), PT(3560, -1290, -2000), PT(-3560, -1290, -2000),
          WHITE);
    sky = flush();
    course();
    for (int i = 0; i < 2; i++)
      skater(&rigs[i]);
    for (int i = 0; i < CARS; i++)
      sedan(i);
  }
  for (int i = 0; i < CARS; i++)
    place(cars[i], traffic(i, g.ticks), lane(i), 0);
  float s = g.s;
  for (int part = 0; part < COUNT; part++)
    sections[part]->visible = FIRST + part * SECTION + SECTION > s - 10 && FIRST + part * SECTION < s + 300;
  for (int j = 0; j < 2; j++) {
    Rig *r = &rigs[j];
    float steer = j ? g.steer : curve(g.rival) * 35;
    float slide = j ? g.slide : 0, tuck = j ? g.tuck : .65f;
    float x = j ? g.x : passingLine();
    float angle = steer * (.76f * slide - .09f);
    float sun = angle - heading(j ? s : g.rival);
    motion(&r->suit, tuck, slide, steer, WHITE, sun);
    motion(&r->jersey, tuck, slide, steer, t3_color_hex(j ? 0xff5526 : 0x1cbbdf), sun);
    place(r->body, j ? s : g.rival, x, angle);
  }
  float yaw = heading(s + 3) + .042f * g.steer;
  float back = 3.91f + .36f * g.tuck;
  float x = road(s) + g.x - back * sinf(yaw), y = grade(s) + 2.32f - .42f * g.tuck, z = -s + back * cosf(yaw);
  t3_object_set_position(eye, x, y, z);
  t3_object_look_at(eye, x + sinf(yaw), y - .255f, z - cosf(yaw));
  float pan = -410 - 1350 * yaw;
  t3_object_set_position(sky, x + pan * cosf(yaw), y, z + pan * sinf(yaw));
  t3_object_set_quaternion(sky, eye->base.quaternion);
  t3_renderer_reset_bindings(render);
  t3_renderer_set_size(render, w, h);
  cw_render3d_window_target(render);
  t3_renderer_render(render, world, eye);
}
static void shutdownGame(void *u) {
  (void)u;
  if (world)
    t3_release(world);
  if (eye)
    t3_release(eye);
  if (render) {
    for (int i = 0; i < PLAIN; i++)
      cw_res_release(surface[i]);
    cw_res_release(kit);
    t3_renderer_destroy(render);
  }
}
