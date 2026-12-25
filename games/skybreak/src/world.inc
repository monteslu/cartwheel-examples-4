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
static t3_object *parent, *racer, *sky;
enum {
  VISTA,
  STONE,
  GRASS,
  SOIL,
  PINE,
  PUFF,
  DAWN,
  EMBER,
  BLOOM,
  ROCK,
  REEF,
  MESA,
  FROST,
  PLAIN,
  MAXV = 30000
};
static cw_res surface[PLAIN];
static float opacity = 1;
static int n, tex, route = -1;
static P xyz[MAXV];
static Tint rgb[MAXV];
static t3_vec2 uv[MAXV];
// Scene-owned batches. Exclude entire bands once the rider has passed
// above their top or they are below the backdrop. Never cull the moving bike.
typedef struct {
  t3_object *mesh;
  float highest, lowest;
} Band;
static Band bands[512];
static unsigned bandCount;
static bool staticCourse;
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
  if (tex == PINE || tex == BLOOM)
    mat->alpha_test = .38f;
  if (opacity < 1) {
    mat->transparent = true;
    mat->opacity = opacity;
    mat->depth_write = false;
  }
  mat->fog = tex != VISTA && tex != DAWN && tex != EMBER && (tex < REEF || tex > FROST);
  mat->vertex_colors = true;
  mat->side = T3_DOUBLE_SIDE;
  t3_mesh *mesh = t3_mesh_new(geo, mat);
  t3_object_add(parent, mesh);
  if (staticCourse && bandCount < sizeof bands / sizeof bands[0]) {
    Band *band = &bands[bandCount++];
    *band = (Band){(t3_object *)mesh, xyz[0].y, xyz[0].y};
    for (int i = 1; i < n; i++) {
      if (xyz[i].y > band->highest)
        band->highest = xyz[i].y;
      if (xyz[i].y < band->lowest)
        band->lowest = xyz[i].y;
    }
  }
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
    if (tex == ROCK && (base > 1 || top > 1)) {
      // Project each face along its dominant horizontal axis, keeping the
      // grain in world units even on the tallest sea stacks.
      P corners[] = {l, r, h, h, j, l};
      for (int k = 0; k < 6; k++) {
        P p = corners[k];
        float u = fabsf(m.x) > fabsf(m.z) ? p.z : p.x;
        vertex(p, c, u * .033f + p.y * .006f, p.y * .028f - u * .013f);
      }
    } else
      panel(l, r, h, j, c);
    if (top > 0)
      tri(j, h, b, c);
    if (base > 0)
      tri(r, l, a, c);
    q = m;
  }
}
static float width(float s) {
  return .65f + .06f * sinf(s * 1.18f) + .035f * cosf(s * 3.6f) + .12f * cosf(.38f * s);
}
static P ground(float s, float x) {
  float d = fmaxf(0, fabsf(x) - .8f);
  float cliff = fmaxf(0, fabsf(x) - edge(route, s));
  return PT(path(route, s) + x,
            elevation(route, s) - 4.4f * cliff * cliff -
                d * d * (.084f + .037f * sinf(.44f * s + x) + .006f * x * x) - .013f * cosf(x * 8 + s * .3f),
            -s);
}
static void turf(float s, int i, int layer) {
  float rim = edge(route, s);
  float track = fminf(width(s), rim * .86f);
  float x = i * track;
  if (abs(i) > 1)
    x = (i < 0 ? -1 : 1) *
        (abs(i) <= 6 ? track + (rim - track) * (abs(i) - 1) * .2f : rim + .46f * (abs(i) - 6));
  P a = ground(s, x);
  // Continue down the exposed rock face with height-based UVs, so texels
  // stay small even where the cross section drops nearly vertically.
  if (layer == 2) {
    float depth = elevation(route, s) - a.y;
    float wear = .86f + .18f * sinf(2.1f * s + .64f * depth) + .12f * cosf(depth * .39f + s * .78f);
    vertex(a,
           lit(t3_color_hex(route == CATHEDRAL ? 0xff7840
                            : route == ICEFALL ? 0x93eaff
                                               : 0xabc4e4),
               wear),
           s * .11f + .06f * cosf(depth * .33f), depth * .117f + .12f * sinf(.28f * s));
    return;
  }
  float sun =
      .84f + .19f * cosf(x * .92f + s * .47f) + .13f * sinf(s * 1.44f - x * 2.4f) + .12f * cosf(s * .167f);
  float shade = fminf(1, .42f + fabsf(sinf(s * .082f + x * .232f - 1.86f + .71f * cosf(s * .246f))) * .96f);
  float rimLight = fmaxf(0, x) * .22f;
  Tint light = route == 2 ? WHITE : t3_color_hex(route == 1 ? 0xffc388 : 0xffe5b0);
  if (route == CATHEDRAL)
    light = (Tint){1.6f, .58f, .26f};
  if (route == ICEFALL)
    light = tex == SOIL ? (Tint){1.25f, 2.3f, 4.5f} : (Tint){1.45f, 2.55f, 4.2f};
  light.r += rimLight + (route == 1 && tex == GRASS ? 1.2f : 0);
  float shadow = 1 - shade;
  light.r *= 1 - .8f * shadow;
  light.b += .82f * shadow;
  light.g += .13f * shadow;
  if (tex == SOIL) {
    sun *= i ? .60f : 1.32f;
    if (!i)
      x = .13f * sinf(s * 1.6f);
    a = ground(s, x);
  } else
    sun *= fmaxf(.26f, 1 - .048f * x * x);
  vertex(a, lit(light, sun * shade * 1.19f), a.x * .235f + .09f * s + .16f * cosf(s * .48f),
         s * .226f - .114f * x + .12f * sinf(x * .58f + s * .68f));
}
// Crossing foliage planes keep their depth as the rider passes.
static void pine(P base, float size) {
  int tree = (int)(3 * rnd());
  float l = tree / 3.f + .003f, r = l + .327f;
  float angle = rnd() * .8f - .4f;
  float spread = size * (.17f + .10f * rnd());
  float light = .77f + .54f * rnd();
  for (int j = 0; j < 2; j++, angle += 1.57f) {
    P v = PT(cosf(angle) * spread, 0, sinf(angle) * spread);
    P a = add(base, v), b = add(base, mul(v, -1)), h = PT(size * (rnd() - .5f) * .1f, size, 0);
    Tint c = lit(WHITE, light), d = lit(t3_color_hex(0xb7ceaf), light * .56f);
    vertex(a, d, l, .998f);
    vertex(b, d, r, .998f);
    vertex(add(a, h), c, l, .002f);
    vertex(add(a, h), c, l, .002f);
    vertex(add(b, h), c, r, .002f);
    vertex(b, d, r, .998f);
  }
}
// Tip the foliage toward the normal of each slope. The vertical relief
// makes upright billboards disappear when looking straight down.
static void flowers(int end) {
  material(BLOOM);
  seed = 987203 + route;
  for (int i = 0; i < end * 6; i++) {
    float s = (i + rnd()) / 6, side = rnd() < .5f ? 1 : -1;
    float verge = width(s) + .13f, space = edge(route, s) - verge;
    if (space < .25f || voidAt(route, s))
      continue;
    float x = side * (verge + space * rnd());
    float patch = sinf(.72f * s + side) + .57f * cosf(1.43f * s - 3 * x) + .73f * sinf(.19f * s);
    bool bloom = patch > .41f && rnd() < .57f;
    int type = bloom ? (int)(rnd() * 3) : 3;
    float h = (.13f + .25f * rnd()) * (bloom ? 1.55f : .87f);
    float w = h * (.27f + .41f * rnd());
    float pitch = atanf(elevation(route, s - .5f) - elevation(route, s + .5f));
    P normal = PT(0, cosf(pitch), -sinf(pitch));
    P foot = add(ground(s, x), mul(normal, -.045f));
    P tip = add(foot, add(mul(normal, h), PT((rnd() - .5f) * .19f, .04f, 0)));
    P across = PT(w, 0, 0);
    Tint root = lit(t3_color_hex(0x75923c), .48f),
         light = lit(t3_color_hex(route == 1 ? 0xffcf83 : 0xfff7dc), .92f + .68f * rnd());
    float l = .25f * type + .006f, r = l + .238f;
    if (rnd() < .5f) {
      float tmp = l;
      l = r;
      r = tmp;
    }
    vertex(add(foot, across), root, l, .995f);
    vertex(add(foot, mul(across, -1)), root, r, .995f);
    vertex(add(tip, across), light, l, .005f);
    vertex(add(tip, across), light, l, .005f);
    vertex(add(tip, mul(across, -1)), light, r, .005f);
    vertex(add(foot, mul(across, -1)), root, r, .995f);
  }
}
static void forest(int end) {
  material(PINE);
  seed = 68115 + route;
  for (float s = 48; route < TIDEFALL && s < end; s += 32 + 49 * rnd()) {
    int side = rnd() < .5f ? 1 : -1;
    int count = 2 + (int)(rnd() * 5);
    for (int j = 0; j < count; j++) {
      float x = side * (3.20f + rnd() * .68f);
      float t = s + 5 * rnd();
      if (voidAt(route, t) || edge(route, t) < 2)
        continue;
      P root = ground(t, x);
      pine(add(root, PT(0, -.9f, 0)), 3 + rnd() * 5);
    }
  }
  material(ROCK);
  for (int i = 0; i < end * 2; i++) {
    float s = (i + rnd()) * .5f, x = (1.21f + rnd() * 3.5f) * (rnd() < .5f ? -1 : 1);
    float r = .04f + .16f * rnd() * (fabsf(x) - 1);
    if (voidAt(route, s) || fabsf(x) > edge(route, s))
      continue;
    P base = ground(s, x);
    rod(add(base, PT(0, -r, 0)), add(base, PT(.14f * r, r * rnd(), 0)), 1.16f * r, .51f * r, 0xffedc5, 7);
  }
}
// Match both sides of the cut to the outside rows of the cliff mesh.
static void cliffVertex(float s, int column, int row) {
  float u = column / 8.f, rim = edge(route, s);
  P p = ground(s, u * rim);
  P side = ground(s, copysignf(rim + .46f * row, u));
  float depth = elevation(route, s) - side.y;
  float grain = sinf(13.3f * u + s + depth * .2f) * cosf(u * 4.12f - s * .37f);
  if (row) {
    p.x = path(route, s) + u * (rim + .46f * row);
    p.y = side.y + .22f * (1 - u * u) * grain;
    p.z += .28f * (1 - u * u) * grain;
  }
  float light = (1.12f + .35f * grain + .32f * u) / (1 + .088f * depth);
  unsigned face = route == CATHEDRAL ? 0xff813e : route == ICEFALL ? 0xbceaff : 0xffeed5;
  vertex(p, lit(t3_color_hex(face), light), p.x * .134f + s * .17f, p.y * .094f + grain * .043f);
}
static void ridge(int length) {
  for (int j = 0; j < 3; j++) {
    material(j == 2 ? ROCK : j ? (route >= CATHEDRAL ? ROCK : GRASS) : SOIL);
    for (int f = -9; f < length * 2; f++) {
      float a = f / 2.f, b = (f + 1) / 2.f;
      if (voidAt(route, (a + b) * .5f))
        continue;
      for (int i = -12; i < 12; i++) {
        if ((i < -6 || i >= 6 ? 2 : i >= -1 && i < 1 ? 0 : 1) != j)
          continue;
        turf(a, i, j);
        turf(a, i + 1, j);
        turf(b, i, j);
        turf(b, i, j);
        turf(a, i + 1, j);
        turf(b, i + 1, j);
      }
    }
  }
  // Cap the exposed dirt at each lip so the ridge has a solid cross section.
  material(ROCK);
  for (int i = 45; i < length - 60; i += 45) {
    float half = gap(route, i / 45);
    if (!half)
      continue;
    for (int side = -1; side <= 1; side += 2) {
      float s = i + side * half;
      for (int j = -8; j < 8; j++) {
        for (int row = 0; row < 6; row++) {
          cliffVertex(s, j, row);
          cliffVertex(s, j + 1, row);
          cliffVertex(s, j + 1, row + 1);
          cliffVertex(s, j, row);
          cliffVertex(s, j + 1, row + 1);
          cliffVertex(s, j, row + 1);
        }
      }
    }
  }
  material(PLAIN);
  for (int i = 45; i <= length - 60; i += 45) {
    bool end = i == length - 60;
    float span = gap(route, i / 45), lip = i - span;
    if (span) {
      // Broken red takeoff line and bright arrows on the approach.
      for (int side = -1; side <= 1; side += 2) {
        for (int arrow = 0; arrow < 3; arrow++) {
          float s = lip - 1.1f - arrow * 1.4f;
          P off = PT(0, .055f, -.025f);
          panel(add(ground(s, .02f * side), off), add(ground(s - .35f, .47f * side), off),
                add(ground(s - .53f, .47f * side), off), add(ground(s - .18f, .02f * side), off),
                t3_color_hex(arrow ? 0xffed78 : 0xff311b));
        }
        P tip = ground(lip, side * 1.45f);
        rod(ground(lip, 0), tip, .055f, .055f, 0xff2c1b, 5);
        P landing = ground(i + span, side * 1.45f);
        rod(ground(i + span, 0), landing, .055f, .055f, 0x81ffba, 5);
      }
    }
    for (int side = -1; side <= 1; side += 2) {
      P p = ground(lip, end ? side * 4 : span ? side * 1.45f : gate(route, i / 45) + side * 1.05f);
      if (end)
        p.y = elevation(route, i) - 6;
      float pitch = atanf((elevation(route, i - 1) - elevation(route, i + 1)) * .5f);
      P up = PT(0, cosf(pitch), -sinf(pitch));
      P a = add(p, end ? PT(0, 10, 0) : mul(up, 1.34f));
      rod(add(p, PT(0, -.4f, 0)), a, .035f, .027f, 0x182438, 6);
      panel(a, add(a, add(PT(side * .36f, 0, .05f), mul(up, -.12f))),
            add(a, add(PT(side * .26f, 0, .05f), mul(up, -.66f))), add(a, mul(up, -.61f)),
            t3_color_hex(span ? 0xff1327 : 0xff6407));
      if (end && side == 1)
        for (int j = 0; j < 16; j++)
          for (int k = 0; k < 2; k++) {
            P o = add(a, PT(-j * .5f, -k * .5f, 0));
            panel(o, add(o, PT(-.5f, 0, 0)), add(o, PT(-.5f, -.5f, 0)), add(o, PT(0, -.5f, 0)),
                  t3_color_hex((k + j) % 2 ? 0xffffff : 0x111827));
          }
    }
  }
}
// Suspended cathedral viaducts. Offset the two feet in depth to expose the soffit.
static P arch(P origin, float angle, float radius, float tilt, float z) {
  float x = cosf(angle) * radius;
  return add(origin, PT(x, sinf(angle) * radius, tilt * x + z));
}
static void facade(P a, P b, P c, P d, float u, float v, float span, float gain) {
  Tint bright = lit(t3_color_hex(route == 2 ? 0xeaffff : 0xffdfae), gain * 1.26f);
  Tint dark = lit(t3_color_hex(0xa2bfef), gain * .57f);
  vertex(a, dark, u, v);
  vertex(b, dark, u + span, v);
  vertex(c, bright, u + span, v + span);
  vertex(a, dark, u, v);
  vertex(c, bright, u + span, v + span);
  vertex(d, bright, u, v + span);
}
// Districts wrap around the descent, tilted like the terraces of a crater.
// They are wide enough to frame the next district through the opening.
static P orbit(P o, float angle, float radius, float tilt) {
  float x = cosf(angle) * radius, z = sinf(angle) * radius;
  return add(o, PT(x, x * tilt + .17f * z, z));
}
// Each envelope is sewn from lobed strips. A bright seam on the sunward
// edge and a warm throat keep the silhouette readable against the river.
static P silk(P o, float r, float a, float t) {
  float radius = r * (.111f + .889f * powf(fmaxf(0, sinf(t * 3.1415926f)), .69f) * (.67f + .56f * t));
  radius *= .84f - .018f * cosf(12 * a);
  return add(o, PT(radius * cosf(a), r * (2.48f * t - 1.42f), radius * sinf(a)));
}
static Tint silkLight(unsigned col, float a, float t) {
  float seam = .78f - .19f * cosf(12 * a);
  float sun = fmaxf(0, .72f * cosf(a) + .64f * (2 * t - 1) - .18f * sinf(a));
  Tint c = lit(t3_color_hex(col), seam * (.26f + sun * 1.09f));
  c.r += .17f * sun * sun + .06f * (1 - t);
  c.b += .03f * (1 - sun);
  return c;
}
static void balloon(P o, float r, int pattern) {
  static const unsigned silkColors[][2] = {{0xc51d39, 0xffbd32},
                                           {0x086583, 0xffe7a2},
                                           {0xff7322, 0x662448},
                                           {0x283559, 0xfca740},
                                           {0x8b245b, 0xff7052}};
  for (int i = 0; i < 36; i++) {
    float a = i * 6.2831853f / 36, b = (i + 1) * 6.2831853f / 36;
    for (int j = 0; j < 12; j++) {
      float t = j / 12.f, f = (j + 1) / 12.f;
      P p = silk(o, r, a, t), q = silk(o, r, b, t), l = silk(o, r, a, f), h = silk(o, r, b, f);
      unsigned col = silkColors[pattern][((i / 3) + (pattern == 2 ? j / 3 : 0)) % 2];
      if (j == 2 || j == 10 || (pattern == 1 && j == 6))
        col = 0xffefd0;
      Tint pa = silkLight(col, a, t), pb = silkLight(col, b, t), pc = silkLight(col, b, f),
           pd = silkLight(col, a, f);
      vertex(p, pa, 0, 0);
      vertex(q, pb, 0, 0);
      vertex(h, pc, 0, 0);
      vertex(p, pa, 0, 0);
      vertex(h, pc, 0, 0);
      vertex(l, pd, 0, 0);
    }
    if (i % 9 == 0)
      rod(silk(o, r, a, 0), add(o, PT(.09f * r * cosf(a), -1.68f * r, .09f * r * sinf(a))), .007f * r,
          .006f * r, 0x36201b, 4);
  }
  rod(add(o, PT(0, 1.055f * r, 0)), add(o, PT(0, 1.072f * r, 0)), .13f * r, .087f * r, 0x6b2b24, 12);
  rod(add(o, PT(0, -1.84f * r, 0)), add(o, PT(0, -1.67f * r, 0)), .107f * r, .137f * r, 0x7d3f23, 8);
  rod(add(o, PT(0, -1.54f * r, 0)), add(o, PT(0, -1.41f * r, 0)), .024f * r, .05f * r, 0xffbd43, 6);
}
static void flotilla(int end) {
  material(PLAIN);
  seed = 432115 + route;
  int pattern = route;
  for (float s = 34; s < end; s += 110 + rnd() * 165) {
    float side = s == 34 ? -1 : rnd() > .5f ? 1 : -1;
    float x = side * (34 + 47 * rnd());
    P o = PT(x, elevation(route, s) - 32, -s - 14);
    float radius = 7.5f + 5 * rnd();
    if (s == 34) {
      o = route == 0 ? PT(-26, -22, -41) : route == 1 ? PT(32, -27, -53) : PT(-45, -28, -64);
      radius = route == 0 ? 4.5f : 6.5f;
    }
    balloon(o, radius, pattern % 5);
    if (rnd() < .45f)
      balloon(add(o, PT(43 * side, -58, -43)), 6 + rnd() * 5, (pattern + 3) % 5);
    pattern += 2;
  }
}
// Copper roofs with a flared eave, lantern and gold finial.
static void crown(P top, float w, float height, int style) {
  unsigned patina = style == 1 ? 0x13777f : style == 2 ? 0x23455c : 0x31596c;
  P eave = add(top, PT(0, .09f * w, 0));
  P middle = add(top, PT(0, height * (style == 1 ? .47f : .26f), 0));
  P neck = add(top, PT(0, height * .71f, 0));
  P point = add(top, PT(0, height, 0));
  rod(top, eave, 1.52f * w, 1.56f * w, 0xf4c57c, 10);
  rod(eave, middle, 1.54f * w, (style == 1 ? 1.02f : .79f) * w, patina, 10);
  rod(middle, neck, (style == 1 ? 1.02f : .79f) * w, .22f * w, patina, 10);
  rod(neck, add(neck, PT(0, .12f * w, 0)), .26f * w, .27f * w, 0xffcf79, 8);
  rod(neck, point, .22f * w, .013f * w, 0x294558, 7);
  rod(point, add(point, PT(0, w * .46f, 0)), w * .055f, .01f, 0xffcf73, 5);
}
static void terraces(int end) {
  for (int pass = 0; pass < 2; pass++) {
    material(pass ? PLAIN : STONE);
    seed = 4361 + route;
    for (float s = 159; s < end + 60; s += 245 + 230 * rnd()) {
      float r = 178 + 189 * rnd(), tilt = .64f * rnd() - .32f;
      P o = PT((rnd() - .5f) * r * .63f, elevation(route, s), -s);
      float phase = rnd() * 6.28f;
      float arc = s < 200 ? 1.f : .58f + .4f * rnd();
      for (int i = 0; i < 92 * arc; i++) {
        float a = phase + i * 6.2831853f / 92, b = a + 6.2831853f / 92;
        float height = 21 + 29 * (1 + cosf(7 * a + phase)) * rnd() + 89 * rnd() * rnd();
        float w = 5 + 8 * rnd();
        P p = orbit(o, a, r, tilt), q = orbit(o, b, r, tilt), u = orbit(o, a, r + 36, tilt),
          v = orbit(o, b, r + 36, tilt);
        P tower = orbit(o, a, r + 18, tilt), down = PT(0, -32, 0);
        if (!pass) {
          facade(p, q, add(q, down), add(p, down), 0, 0, 1, .48f);
          panel(p, u, v, q, lit(t3_color_hex(0x839897), .65f));
        } else {
          rod(p, q, 1.7f, 1.7f, 0xf9c881, 5);
          rod(u, v, 1.4f, 1.4f, 0xd6a471, 5);
          rod(add(p, down), add(q, down), 2, 2, 0x415878, 5);
          if (i % 4 == 0)
            rod(p, add(p, PT(0, -height, 0)), 4, .1f, 0x293f55, 6);
        }
        if (sinf(a * 5 + phase) + .5f * cosf(a * 9) < -.54f)
          continue;
        P top = add(tower, PT(0, height, 0));
        if (pass) {
          crown(top, w, w * (2.25f + .92f * sinf(2 * a + height)), (int)height % 3);
        } else {
          for (int j = 0; j < 4; j++) {
            float angle = a + j * 1.5707963f;
            P l = add(top, PT(w * cosf(angle), 0, w * sinf(angle))),
              right = add(top, PT(-w * sinf(angle), 0, w * cosf(angle)));
            for (int floor = 0; floor < 3; floor++) {
              P d = PT(0, -height / 3, 0);
              facade(l, right, add(right, d), add(l, d), 0, 0, 1, .7f + .36f * cosf(angle));
              l = add(l, d);
              right = add(right, d);
            }
          }
        }
      }
    }
  }
}
static void city(int end) {
  for (int layer = 0; layer < 2; layer++) {
    material(layer ? PLAIN : STONE);
    seed = 57893 + route;
    for (float s = 48 + route * 4; s < end + 170; s += 180 + rnd() * 160) {
      float r = 107 + 112 * rnd(), tilt = rnd() - .5f;
      P center = PT(path(route, s) + r * (rnd() - .5f) * .62f, elevation(route, s) + 55 + 18 * rnd() - r, -s);
      int blocks = (int)(r * .37f);
      for (int i = 0; i < blocks; i++) {
        float a = (i - .15f * blocks) * 4.49f / blocks, b = a + 4.49f / blocks;
        P p = arch(center, a, r, tilt, 4), q = arch(center, b, r, tilt, 4),
          h = arch(center, a, r + 9, tilt, 4), j = arch(center, b, r + 9, tilt, 4);
        float sun = .73f + .43f * cosf(a) + .18f * rnd();
        float spire = rnd(), size = rnd() * 12 + 4;
        if (!layer) {
          facade(h, j, q, p, i % 3 * .3333f, .3333f * (i % 2), .66667f, sun);
          panel(p, q, add(q, PT(0, 0, -8)), add(p, PT(0, 0, -8)), lit(t3_color_hex(0xbccaff), .3f));
        } else {
          rod(p, q, .41f, .41f, 0xbfae92, 5);
          rod(h, j, .57f, .57f, 0x644734, 6);
          rod(add(h, PT(0, 0, .48f)), add(j, PT(0, 0, .48f)), .19f, .19f, 0xffce72, 5);
          rod(add(p, mul(add(h, mul(p, -1)), .47f)), add(q, mul(add(j, mul(q, -1)), .47f)), .18f, .18f,
              0xf7d8a2, 4);
          rod(add(p, PT(0, 0, .5f)), add(h, PT(0, 0, 1)), .17f, .29f, 0xe5bf86, 5);
          rod(p, h, .32f, .53f, 0xb4a188, 5);
          if (spire < .66f) {
            P tip = arch(center, a, r + 9 + size, tilt, 3);
            P delta = add(tip, mul(h, -1));
            P ledge = add(h, mul(delta, .24f)), neck = add(h, mul(delta, .57f));
            rod(h, ledge, 1.51f, 1.68f, 0x806545, 7);
            rod(ledge, add(ledge, mul(delta, .022f)), 2.01f, 1.95f, 0xf6cf7b, 8);
            rod(ledge, neck, 1.98f, .72f, spire < .28f ? 0x327e82 : 0x32496a, 8);
            rod(neck, tip, .69f, .055f, 0x24455e, 8);
            rod(neck, add(neck, mul(delta, .033f)), .74f, .72f, 0xfdda88, 8);
            rod(tip, add(tip, mul(delta, .106f)), .13f, .018f, 0xffd370, 5);
            if (size > 10)
              rod(p, arch(center, a, r - 4, tilt, 4), .83f, .05f, 0x48566b, 6);
          }
        }
      }
      // Clusters of tower houses around the abutments
      for (int side = -1; side <= 1; side += 2)
        for (int i = 0; i < 9; i++) {
          float x = side * r * (.97f + rnd() * .69f), w = 3 + rnd() * 9;
          P o = add(center, PT(x, rnd() * r * 1.24f, tilt * x - rnd() * 38));
          float peak = w * (.63f + rnd() * 2);
          float span = (i % 3 + 1) / 3.f;
          P eave = add(o, PT(0, 0, -w * .5f));
          if (layer) {
            for (int k = 0; k < 12; k += 2 + i % 3) {
              P cornice = add(o, PT(-w * .53f, -k * w, .1f));
              rod(cornice, add(cornice, PT(w * 1.06f, 0, 0)), w * .047f, w * .047f, 0xb69472, 4);
            }
            for (int j = -1; j <= 1; j += 2) {
              P pillar = add(o, PT(j * w * .48f, 0, 0));
              rod(pillar, add(pillar, PT(0, -w * 13, 0)), w * .04f, w * .12f, 0x807162, 5);
              rod(pillar, add(pillar, PT(0, peak * .43f, 0)), w * .091f, .03f, 0x253944, 6);
            }
            rod(add(eave, PT(0, -13 * w, 0)), add(eave, PT(0, -16 * w, 0)), w * .74f, .08f, 0x495664, 8);
            rod(eave, add(eave, PT(0, peak * .09f, 0)), w * .77f, w * .74f, 0x907857, 8);
            if (i % 4 == 1) {
              rod(eave, add(eave, PT(0, peak * .61f, 0)), w * .64f, w * .45f, 0x236363, 12);
              rod(add(eave, PT(0, peak * .61f, 0)), add(eave, PT(0, peak, 0)), w * .45f, .02f, 0x317679, 12);
            } else
              rod(add(o, PT(0, 0, -w * .5f)), add(o, PT(0, peak, -w * .5f)), w * .74f, .07f,
                  i % 3 ? 0x3c5564 : 0x1b7a78, 8);
            rod(add(o, PT(-w * .55f, 0, 0)), add(o, PT(w * .55f, 0, 0)), .47f, .47f, 0xe4cea6, 5);
          } else
            for (int k = 0; k < 13; k++) {
              P top = add(o, PT(-w * .5f, -k * w, 0)), right = add(top, PT(w, 0, 0)), down = PT(0, -w, 0);
              facade(top, right, add(right, down), add(top, down), i * .33333f, k * span, span,
                     side < 0 ? .89f : .64f);
              P corner = side < 0 ? right : top, back = add(corner, PT(0, 0, -w));
              facade(corner, back, add(back, down), add(corner, down), .3333f, k * span, span, .34f);
            }
        }
    }
  }
}
// Cloud banks sit in world space below the ridge. The rider passes
// over and between them while the valley remains far in the distance.
static void clouds(int end) {
  material(PUFF);
  opacity = .154f;
  seed = 348821 + route;
  for (float s = 20; s < end + 160; s += 33 + rnd() * 79) {
    float side = rnd() < .5f ? 1 : -1;
    P center = PT(side * (30 + 92 * rnd()), elevation(route, s) - 55 - 91 * rnd(), -s);
    int count = 7 + (int)(rnd() * 12);
    for (int i = 0; i < count; i++) {
      float w = 27 + 48 * rnd(), h = w * (.21f + .29f * rnd());
      P p = add(center, PT(88 * rnd() - 44, 8 * rnd() - 4, 32 * rnd() - 16));
      P l = PT(w, 0, 0), up = PT(0, h, -h);
      panel(add(add(p, l), up), add(add(p, mul(l, -1)), up), add(add(p, mul(l, -1)), mul(up, -1)),
            add(add(p, l), mul(up, -1)),
            lit(t3_color_hex(route == 2 ? 0xeafaff : 0xffecd9), .82f + .34f * rnd()));
    }
  }
  flush();
  opacity = 1;
}
static t3_object *dust[16];
static void bike(void) {
  material(PLAIN);
  racer = t3_object_new();
  t3_object_add(parent, racer);
  t3_release(racer);
  parent = racer;
  for (int i = -1; i <= 1; i += 2) {
    P hub = PT(0, .35f, i * .62f), last = add(hub, PT(0, .35f, 0));
    for (int k = 1; k <= 28; k++) {
      float a = k * 6.2831853f / 28;
      P next = add(hub, PT(0, .35f * cosf(a), .35f * sinf(a)));
      rod(last, next, .046f, .046f, 0x161520, 7);
      rod(hub, next, .004f, .004f, 0xbac4cb, 3);
      last = next;
    }
    rod(hub, PT(0, .33f, 0), .031f, .031f, 0xff8613, 7);
    rod(hub, PT(0, .91f, i > 0 ? .12f : -.49f), .038f, .028f, 0x53627a, 7);
    P foot = PT(i * .145f, .34f, i * .17f), knee = PT(i * .21f, .73f, -.25f),
      elbow = PT(i * .39f, 1.18f, -.08f);
    rod(PT(i * .1f, 1, .12f), knee, .135f, .095f, 0x20203a, 9);
    rod(knee, foot, .09f, .061f, 0x141827, 8);
    rod(foot, add(foot, PT(0, 0, -.18f)), .08f, .065f, 0xff5313, 8);
    rod(PT(i * .15f, 1.36f, -.19f), elbow, .101f, .072f, 0xff1526, 8);
    rod(elbow, PT(i * .33f, .95f, -.49f), .074f, .049f, 0x1f2028, 7);
  }
  rod(PT(-.4f, .95f, -.49f), PT(.4f, .95f, -.49f), .026f, .026f, 0x121521, 8);
  rod(PT(0, .88f, .12f), PT(0, 1.07f, .09f), .158f, .186f, 0x171c2d, 10);
  rod(PT(0, 1.06f, .11f), PT(0, 1.4f, -.2f), .174f, .224f, 0xff1423, 14);
  rod(PT(0, 1.15f, .055f), PT(0, 1.21f, 0), .196f, .2f, 0xfff7ea, 14);
  rod(PT(0, 1.41f, -.29f), PT(0, 1.57f, -.33f), .119f, .174f, 0x101122, 12);
  rod(PT(0, 1.57f, -.33f), PT(0, 1.67f, -.35f), .177f, .12f, 0xff4706, 12);
  flush();
  opacity = .43f;
  for (int j = 0; j < 16; j++) {
    float a = j * .392699f, b = a + .392699f;
    tri(PT(0, .066f, 0), PT(.38f * cosf(a), .066f, 1.06f * sinf(a)),
        PT(.38f * cosf(b), .066f, 1.06f * sinf(b)), t3_color_hex(0x291828));
  }
  flush();
  parent = (t3_object *)world;
  material(PUFF);
  opacity = .19f;
  for (int j = 0; j < 16; j++) {
    panel(PT(-.52f, .48f, 0), PT(.52f, .48f, 0), PT(.52f, -.48f, 0), PT(-.52f, -.48f, 0),
          t3_color_hex(0xffda98));
    dust[j] = flush();
  }
  opacity = 1;
}
// Project isolated stacks up through the inversion layer at different heights.
static void landmarks(int end) {
  seed = 48327 + route;
  material(ROCK);
  for (float s = 32; s < end; s += 36 + 117 * rnd()) {
    float side = rnd() < .5f ? -1 : 1;
    float x = side * (80 + 150 * rnd()), y = elevation(route, s) - 60 * rnd();
    unsigned stone = route == ICEFALL ? 0xb5ecff : route == TIDEFALL ? 0xa9c3b2 : 0xff8950;
    for (int i = 0; i < 4; i++) {
      P p = PT(x + side * 55 * rnd(), y - 93 * rnd(), -s - 56 * rnd());
      float r = 9 + 21 * rnd();
      float depth = 32 + 2.8f * r;
      P a = add(p, PT(0, -depth, 0));
      for (int j = 0; j < 6; j++) {
        float t = 1 - j / 6.f;
        P b = add(p, PT(6 * rnd(), -depth * (t - 1 / 6.f), 5 * rnd()));
        float q = r * (.7f + .52f * rnd());
        rod(a, b, j ? r : 0, q, j == 5 && route == ICEFALL ? 0xffffff : stone, 6 + i);
        a = b;
        r = q;
      }
      rod(a, add(p, PT(5, route == ICEFALL ? 61 * rnd() : 6, 2)), r, 0, route == TIDEFALL ? 0x9ac643 : stone,
          8);
    }
  }
  if (route == CATHEDRAL) {
    for (float s = 104; s < end; s += 244 + 305 * rnd()) {
      float radius = 35 + 28 * rnd(), skew = rnd() - .5f;
      float side = rnd() < .5f ? -1 : 1;
      P center = PT(path(route, s) + side * (radius + 36 + 40 * rnd()),
                    elevation(route, s) - radius * .39f, -s);
      P last = {0};
      float r = 0;
      for (int j = 0; j <= 24; j++) {
        float theta = 3.141593f * j / 24, x = radius * cosf(theta);
        P a = add(center, PT(x, radius * sinf(theta) + 1.4f * rnd(), skew * x));
        float q = radius * (.09f + .07f * rnd() + .22f * powf(cosf(theta), 4));
        if (j)
          rod(last, a, r, q, 0xff9351, 11);
        if (j == 0 || j == 24)
          rod(add(a, PT(0, -radius, 0)), a, 0, q, 0xed7041, 10);
        last = a;
        r = q;
      }
    }
  } else if (route == TIDEFALL) {
    for (float s = 36; s < end; s += 320 + 236 * rnd()) {
      P p = PT((rnd() < .5f ? -1 : 1) * (24 + rnd() * 13), elevation(route, s) - 12, -s);
      material(ROCK);
      P shelf = add(p, PT(0, -9, 0));
      rod(add(shelf, PT(2, -28, -3)), shelf, 0, 12, 0x70917d, 11);
      rod(shelf, p, 12, 8, 0xa2b8a1, 11);
      material(PLAIN);
      rod(p, add(p, PT(0, .65f, 0)), 8, 6, 0x76ad33, 13);
      for (int i = 0; i < 5; i++)
        rod(add(p, PT(0, i * 4, 0)), add(p, PT(0, i * 4 + 4, 0)), 3.4f - i * .3f, 3.1f - i * .3f,
            i % 2 ? 0xff260d : 0xffffff, 20);
      p.y += 20;
      rod(p, add(p, PT(0, .7f, 0)), 2.3f, 3.2f, 0x16344b, 20);
      rod(add(p, PT(0, .7f, 0)), add(p, PT(0, 4, 0)), 1.85f, 1.85f, 0xffe16b, 16);
      rod(add(p, PT(0, 4, 0)), add(p, PT(0, 6, 0)), 2.55f, .12f, 0xb62013, 16);
      for (int i = 0; i < 12; i++) {
        P a = add(p, PT(1.88f * cosf(i * .5236f), 0, 1.88f * sinf(i * .5236f)));
        rod(a, add(a, PT(0, 4, 0)), .09f, .09f, 0x172533, 6);
      }
    }
  } else {
    material(PLAIN);
    for (float s = 35; s < end; s += 248 + 332 * rnd()) {
      P mid = PT(0, elevation(route, s) + 17, -s);
      float grade = .35f * rnd() - .175f;
      P d = PT(1, grade, .26f);
      for (int k = -1; k <= 1; k += 2) {
        P a = add(mid, mul(d, k * 160));
        rod(add(a, PT(0, -62, 0)), a, 3, 1, 0x183656, 8);
        rod(mid, a, .11f, .11f, 0x162942, 6);
        P p = add(mid, mul(d, k * (17 + 42 * rnd())));
        rod(p, add(p, PT(0, -3, 0)), .14f, .14f, 0x142339, 6);
        float radii[] = {2.35f, 2.95f, 2.85f, 2.5f, 2};
        for (int j = 0; j < 4; j++) {
          P b = add(p, PT(0, j - 7, 0));
          rod(b, add(b, PT(0, 1, 0)), radii[j], radii[j + 1], j == 1 || j == 2 ? 0x203959 : 0xff2417, 8);
        }
      }
    }
  }
  flush();
}
static void view(void) {
  int w, h;
  cw_drawable_size(&w, &h);
  if (!render) {
    render = cw_render3d_window_renderer(w, h);
    eye = t3_perspective_camera_new(77, 1920.f / 1080, .05f, 6000);
    const char *names[] = {"vista.png", "stone.png", "meadow.png", "soil.png",     "pine.png",
                           "puff.png",  "dawn.png",  "ember.png",  "blossoms.png", "gneiss.png",
                           "tide.png",  "mesa.png",  "frost.png"};
    for (int i = 0; i < PLAIN; i++) {
      cw_res_texture_set_srgb(names[i], true);
      surface[i] = cw_res_load(names[i], CW_RES_TEXTURE);
    }
  }
  if (route != g.route) {
    if (world)
      t3_release(world);
    world = t3_scene_new();
    world->fog = t3_fog_linear(
        ((unsigned[]){0xf1d6ae, 0xffb593, 0xadcfe1, 0x98e0e6, 0xffac78, 0xc3def9})[g.route], 60, 2480);
    parent = (t3_object *)world;
    route = g.route;
    material(((int[]){DAWN, EMBER, VISTA, REEF, MESA, FROST})[route]);
    panel(PT(-4680, 2640, -2000), PT(4680, 2640, -2000), PT(4680, -2640, -2000), PT(-4680, -2640, -2000),
          WHITE);
    sky = flush();
    t3_object_set_rotation(sky, -1.04f, 0, 0);
    int end = length(route) + 60;
    staticCourse = true;
    bandCount = 0;
    if (route < TIDEFALL) {
      terraces(end);
      city(end);
      flotilla(end);
    } else
      landmarks(end);
    ridge(end);
    forest(end);
    if (route <= TIDEFALL)
      flowers(end);
    clouds(end);
    staticCourse = false;
    bike();
  }
  float s = g.s, t = g.rival;
  P p = ground(s, g.x), a = ground(t, .45f * sinf(t * .21f) + (1.18f * fmaxf(0, 1 - fabsf(t - s) / 5)));
  int sector = (int)(t / 45 + .5f);
  float arc = gap(route, sector) ? fmaxf(0, 1 - powf((t - 45 * sector) / 5.5f, 2)) : 0;
  float leanAngle = atanf((elevation(route, t - 1) - elevation(route, t + 1)) * .5f);
  t3_object_set_position(racer, a.x, a.y + arc * 1.25f * cosf(leanAngle),
                         a.z - arc * 1.25f * sinf(leanAngle));
  t3_object_set_rotation(racer, atanf((elevation(route, t + 1) - elevation(route, t - 1)) * .5f),
                         (path(route, t - 1) - path(route, t + 1)) * .5f, -.12f * cosf(t * .14f));
  for (int j = 0; j < 16; j++) {
    float u = fmodf(g.tick * .033f + j * .0625f, 1);
    float scale = g.phase == SELECT || arc > 0 ? 0 : (.3f + 1.36f * u) * fminf(1, 5 * (1 - u));
    P d = ground(t - .88f - u * 3.4f, .45f * sinf(t * .21f) + u * cosf(j * 19.67f));
    t3_object_set_position(dust[j], d.x, d.y + .17f + u * .52f, d.z);
    t3_object_set_scale(dust[j], scale, scale, scale);
  }
  float f = g.fallTicks / 60.f;
  float grade = (elevation(route, s) - elevation(route, s + 12)) / 12;
  float pitch = fminf(1.505f, .155f + atanf(.83f * grade) + .038f * g.height);
  // Keep the rider above the normal to the slope. On a miss, momentum
  // carries the view over the lip as the bike drops away.
  float facing = (path(route, s + 9) - path(route, s)) * .086f + .035f * g.lean;
  float x = p.x + copysignf(9 * f, g.x), z = p.z - .84f * sinf(pitch) - f * g.speed * .73f;
  float y = p.y + 1.62f + .43f * grade + g.height - f * g.speed * .73f * grade - 6 * f * f;
  if (g.missedGap) {
    // Carry the view into the break without crossing the far wall.
    z = p.z - .6f - f * .85f;
    x = p.x + g.slide * f * .36f;
    y = p.y + 1.62f + .43f * grade - f * g.speed * grade * .45f - 13 * f * f;
  }
  float dive = fminf(1, f);
  pitch += (1.34f - pitch) * dive * dive * (3 - 2 * dive);
  facing *= 1 - dive;
  t3_object_set_position(eye, x, y, z);
  for (unsigned i = 0; i < bandCount; i++) {
    Band *band = &bands[i];
    band->mesh->visible = band->highest > y - 2450 && band->lowest < y + 380;
  }
  float descent = fminf(1, elevation(route, s) / elevation(route, length(route)));
  float zoom = (route == 2 ? 1 : .945f) + .43f * descent * descent;
  t3_object_set_scale(sky, zoom, zoom, 1);
  t3_object_set_position(sky, x - .17f * s, y, p.z);
  t3_object_look_at(eye, x + facing, y - tanf(pitch), z - 1);
  t3_object_set_quaternion(
      sky, t3_quat_slerp(t3_quat_from_axis_angle(PT(1, 0, 0), -1.04f), eye->base.quaternion, .75f));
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
    t3_renderer_destroy(render);
  }
}
