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
static t3_object *parent, *racer, *player, *sky;
enum {
  VISTA,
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
  MAXV = 75000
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
    panel(l, r, h, j, c);
    if (top > 0)
      tri(j, h, b, c);
    if (base > 0)
      tri(r, l, a, c);
    q = m;
  }
}
static float width(float s) {
  return .43f + .047f * sinf(s * 1.18f) + .025f * cosf(s * 3.6f) + .11f * cosf(.38f * s);
}
static float margin(float s, int side) {
  float cut = .08f * sinf(2.17f * s + side) + .065f * cosf(6.33f * s - side)
              + .051f * sinf(11.13f * s + side * 2.2f);
  return fminf(edge(route, s) * .83f, fmaxf(.24f, width(s) + cut + side * .11f * sinf(.79f * s)));
}
static P ground(float s, float x) {
  float d = fmaxf(0, fabsf(x) - .8f);
  float cliff = fmaxf(0, fabsf(x) - edge(route, s));
  float line = x - .12f * sinf(.79f * s);
  float rut = .061f / (1 + 33 * line * line) + .029f / (1 + 230 * (line + .17f) * (line + .17f));
  float rough = fminf(.074f, fabsf(x) * .073f) * sinf(9 * x + 2.5f * s) * cosf(4 * x - 4.8f * s);
  return PT(path(route, s) + x,
            elevation(route, s) + rough - rut - 4.4f * cliff * cliff -
                d * d * (.084f + .037f * sinf(.44f * s + x) + .006f * x * x) - .013f * cosf(x * 8 + s * .3f),
            -s);
}
// Grow uneven spurs below the rideable lip. The high flank changes sides
// with the ridgeline, leaving the opposite edge exposed to the valley.
static P flank(float s, int side, int row) {
  float rim = edge(route, s);
  P p = ground(s, side * rim);
  float phase = s + 173 * route;
  float swell = side * (.68f * cosf(.039f * phase) + .36f * sinf(.097f * phase)
                         + .19f * cosf(.213f * phase));
  float bank = fminf(1, fmaxf(0, .38f + swell));
  // Erosion narrows both ends of a washout before the exposed cut.
  int sector = (int)(s / 45 + .5f);
  float half = gap(route, sector);
  if (half) {
    float t = fminf(1, fmaxf(0, (fabsf(s - 45 * sector) - half) / 12));
    bank *= t * t * (3 - 2 * t);
  }
  float u = fminf(1, row / 6.f);
  float fold = .54f * sinf(.37f * s + side * 2 + 3 * u) + .46f * cosf(.164f * s - 5 * u);
  float span = 2 + bank * (13 + 4 * fold);
  p.x += side * (1.6f * u + span * u * u);
  p.y -= u * (7 - bank * 4 + fold) + u * u * (18 - bank * (19 + 5 * fold));
  p.y -= 5 * u * u * u * u * u * u;
  if (row > 6) {
    float v = (row - 6) / 4.f;
    p.x += side * v * (7 + 3 * fold);
    p.y -= 145 * v * v;
  }
  return p;
}
static void turf(float s, int i, int layer) {
  float rim = edge(route, s);
  int side = i < 0 ? -1 : 1;
  float track = margin(s, side);
  float x = i * track * .25f;
  if (layer == 1)
    x = side * (track + (rim - track) * (abs(i) - 1) * .2f);
  P a = layer >= 2 ? flank(s, side, abs(i) - 6) : ground(s, x);
  // Continue down the exposed rock face with height-based UVs, so texels
  // stay small even where the cross section drops nearly vertically.
  if (layer == 3) {
    float depth = elevation(route, s) - a.y;
    float wear = .86f + .18f * sinf(2.1f * s + .64f * depth) + .12f * cosf(depth * .39f + s * .78f);
    vertex(a,
           lit(t3_color_hex(route == CATHEDRAL ? 0xff7840
                            : route == ICEFALL ? 0x93eaff
                                               : 0xabc4e4),
               wear),
           s * .11f + a.x * .071f + .06f * cosf(depth * .33f), depth * .117f + .12f * sinf(.28f * s));
    return;
  }
  x = a.x - path(route, s);
  float sun =
      .84f + .19f * cosf(x * .92f + s * .47f) + .13f * sinf(s * 1.44f - x * 2.4f) + .12f * cosf(s * .167f);
  float shade = fminf(1, .42f + fabsf(sinf(s * .082f + x * .232f - 1.86f + .71f * cosf(s * .246f))) * .96f);
  float rimLight = fminf(2, fmaxf(0, x)) * .08f;
  Tint light = route == 2 ? WHITE : t3_color_hex(route == 1 ? 0xffc388 : 0xddeab8);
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
    float wear = fabsf(x - .12f * sinf(.79f * s));
    sun *= (.74f + .63f / (1 + 15 * wear * wear)) * (abs(i) == 4 ? .54f : 1);
    if (route <= TIDEFALL)
      light = (Tint){1.24f, 1.13f, 1.01f};
    vertex(a, lit(light, sun * shade), .45f + x * .51f + .16f * sinf(.66f * s) + .024f * s,
           (s - a.y * .66f) * .247f + .06f * cosf(2.07f * s + x));
    return;
  } else
    sun *= fmaxf(.42f, 1 - .018f * x * x);
  vertex(a, lit(light, sun * shade * 1.19f), a.x * .235f + .09f * s + .16f * cosf(s * .48f),
         (s - a.y * .57f) * .22f - .114f * x + .12f * sinf(x * .58f + s * .68f));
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
  for (int i = 0; i < end * 12; i++) {
    float s = (i + rnd()) / 12, side = rnd() < .5f ? 1 : -1;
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
    P base = ground(s, x);
    if (i % 2) {
      base = flank(roundf(s * 2) * .5f, side, 1 + (int)(5 * rnd()));
      if (fabsf(base.x - path(route, s)) < 3)
        continue;
    }
    P foot = add(base, mul(normal, -.045f));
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
      int row = 3 + (int)(rnd() * 4);
      float t = s + 5 * rnd();
      if (voidAt(route, t) || edge(route, t) < 2)
        continue;
      P root = flank(t, side, row);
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
  P side = flank(s, u < 0 ? -1 : 1, row);
  float v = fmaxf(0, row - 6) / 4;
  float center = 1.8f * row + 145 * v * v;
  float depth = center + u * u * (elevation(route, s) - side.y - center);
  float grain = sinf(13.3f * u + s + depth * .2f) * cosf(u * 4.12f - s * .37f);
  if (row) {
    p.x = path(route, s) + fabsf(u) * (side.x - path(route, s));
    p.y = elevation(route, s) - depth + .22f * (1 - u * u) * grain;
    p.z += .28f * (1 - u * u) * grain;
  }
  float light = (1.12f + .35f * grain + .32f * u) / (1 + .088f * depth);
  unsigned face = route == CATHEDRAL ? 0xff813e : route == ICEFALL ? 0xbceaff : 0xffeed5;
  vertex(p, lit(t3_color_hex(face), light), p.x * .134f + s * .17f, p.y * .094f + grain * .043f);
}
static void ridge(int length) {
  for (int j = 0; j < 4; j++) {
    material(j == 0 ? SOIL : j == 3 || route >= CATHEDRAL ? ROCK : GRASS);
    for (int f = -20; f < length * 4; f++) {
      float a = f / 4.f, b = (f + 1) / 4.f;
      if (voidAt(route, (a + b) * .5f))
        continue;
      for (int i = -16; i < 16; i++) {
        if (j == 0 ? (i < -4 || i >= 4) : (i < -12 || i >= 12 ? 3 : i < -6 || i >= 6 ? 2 : i >= -1 && i < 1 ? 0 : 1) != j)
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
        for (int row = 0; row < 10; row++) {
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
// Soft cross sections for clothing, pads and helmet. The light direction
// matches the sun on the left side of the valley.
static void shell(P a, P b, float width, float depth, unsigned color, float folds) {
  P axis = unit(add(b, mul(a, -1)));
  P front = unit(cross(PT(1, 0, 0), axis)), right = cross(axis, front);
  float len = sqrtf((b.x-a.x)*(b.x-a.x)+(b.y-a.y)*(b.y-a.y)+(b.z-a.z)*(b.z-a.z));
  P prev[33], row[33];
  Tint old[33], shade[33];
  for (int k = 0; k <= 20; k++) {
    float lat = (k - 10) * .15707963f;
    float u = sinf(lat), radius = powf(fmaxf(0, cosf(lat)), .64f);
    P center = add(a, mul(axis, len * (.5f + .5f * u)));
    for (int j = 0; j <= 32; j++) {
      float theta = j * .19634954f;
      P radial = add(mul(right, sinf(theta)), mul(front, cosf(theta)));
      float wrinkle = folds * sinf(37 * u + 3 * cosf(theta) + sinf(5 * theta)) * cosf(2 * theta - u);
      float r = radius * (1 + .033f * wrinkle);
      row[j] = add(center, add(mul(right, width * r * sinf(theta)), mul(front, depth * r * cosf(theta))));
      P normal = unit(add(mul(radial, radius), mul(axis, u * u * u + .29f * wrinkle)));
      float sun = fmaxf(0, -.71f * normal.x + .68f * normal.y + .18f * normal.z);
      float rim = powf(fmaxf(0, 1 - fabsf(normal.z)), 4);
      float glint = powf(fmaxf(0, -.45f * normal.x + .58f * normal.y + .67f * normal.z), 18);
      Tint c = lit(t3_color_hex(color), .29f + sun * .92f + .19f * rim);
      float spec = .055f * rim + (.32f - .25f * folds) * glint;
      shade[j] = (Tint){c.r + spec, c.g + spec, c.b + spec * 1.1f + .012f};
      if (!k || !j) continue;
      vertex(prev[j-1], old[j-1], 0, 0);
      vertex(prev[j], old[j], 0, 0);
      vertex(row[j], shade[j], 0, 0);
      vertex(prev[j-1], old[j-1], 0, 0);
      vertex(row[j], shade[j], 0, 0);
      vertex(row[j-1], shade[j-1], 0, 0);
    }
    memcpy(prev, row, sizeof row);
    memcpy(old, shade, sizeof shade);
  }
}
static t3_object *playerShadow, *rivalShadow;
static t3_object *bike(bool local) {
  material(PLAIN);
  t3_object *body = t3_object_new();
  t3_object_add(parent, body);
  t3_release(body);
  parent = body;
  unsigned jersey = local ? 0x00cddd : 0xff1423;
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
    shell(PT(i * .1f, 1.05f, .15f), knee, .113f, .117f, 0x253143, .94f);
    shell(knee, foot, .073f, .081f, 0x192431, .42f);
    shell(foot, add(foot, PT(0, -.025f, -.2f)), .068f, .06f, 0xe35715, .2f);
    P shoulder = PT(i * .14f, 1.38f, -.18f);
    P hand = PT(i * .33f, .95f, -.49f);
    shell(shoulder, elbow, .098f, .093f, jersey, .86f);
    shell(elbow, hand, .067f, .064f, 0x273042, .7f);
    shell(add(elbow, PT(0, .037f, 0)), add(elbow, PT(0, -.08f, -.04f)), .078f, .08f, 0x11141a, .25f);
    shell(hand, add(hand, PT(0, -.04f, -.085f)), .064f, .061f, 0x1b2027, .42f);
    for (int j = 0; j < 3; j++) {
      float u = .57f + .077f * j;
      P m = add(mul(shoulder, 1-u), mul(elbow, u));
      rod(m, add(m, mul(add(elbow, mul(shoulder,-1)), .038f)), .098f, .097f,
          j == 1 ? 0xf7ebdf : 0x192b35, 24);
    }
  }
  rod(PT(-.4f, .95f, -.49f), PT(.4f, .95f, -.49f), .026f, .026f, 0x121521, 8);
  shell(PT(0, .83f, .13f), PT(0, 1.13f, .08f), .184f, .136f, 0x1d283b, .88f);
  shell(PT(0, .976f, .16f), PT(0, 1.47f, -.255f), .217f, .143f, jersey, 1);
  shell(PT(0, 1.34f, -.21f), PT(0, 1.57f, -.32f), .091f, .102f, 0x1b2429, .55f);
  unsigned lid = local ? 0xffa51b : 0xff3216;
  shell(PT(0, 1.414f, -.29f), PT(0, 1.74f, -.356f), .161f, .198f, 0x13171e, .04f);
  shell(PT(0, 1.523f, -.31f), PT(0, 1.755f, -.353f), .17f, .209f, lid, .06f);
  shell(PT(0, 1.596f, -.39f), PT(0, 1.613f, -.634f), .142f, .022f, 0x202326, .04f);
  shell(PT(0, 1.05f, .232f), PT(0, 1.476f, -.116f), .137f, .096f, 0x192c3a, .73f);
  shell(PT(0, 1.106f, .253f), PT(0, 1.392f, .011f), .111f, .078f, 0x354859, .82f);
  for (int side = -1; side <= 1; side += 2) {
    for (int j = 0; j < 3; j++) {
      float x = side * (.041f + j * .043f), y = 1.745f - j*j*.009f;
      shell(PT(x, y - .047f, -.186f), PT(x, y + .008f, -.398f), .014f, .015f, 0x090d10, .025f);
    }
    rod(PT(.104f * side, 1.095f, .223f), PT(.119f * side, 1.411f, -.023f), .01f, .008f, jersey, 9);
    rod(PT(.072f * side, 1.146f, .275f), PT(.072f * side, 1.329f, .119f), .009f, .009f, 0xe0f3e4, 9);
    for (int j = 0; j < 3; j++) {
      float y = 1.19f + .046f * j;
      rod(PT(.071f * side, y, .252f - .042f*j), PT(0, y-.041f, .298f-.042f*j), .007f, .007f, jersey, 7);
    }
    rod(PT(.07f * side, .35f, .62f), PT(.07f * side, .89f, .12f), .023f, .026f, 0xb9cad1, 6);
    rod(PT(.052f * side, .35f, -.62f), PT(.052f * side, .84f, -.53f), .033f, .029f, 0xe79825, 8);
  }
  rod(PT(0, .33f, 0), PT(0, .84f, -.53f), .06f, .046f, jersey, 9);
  rod(PT(0, .86f, .13f), PT(0, .84f, -.53f), .038f, .043f, jersey, 9);
  flush();
  opacity = .43f;
  for (int j = 0; j < 16; j++) {
    float a = j * .392699f, b = a + .392699f;
    tri(PT(0, .066f, 0), PT(.38f * cosf(a), .066f, 1.06f * sinf(a)),
        PT(.38f * cosf(b), .066f, 1.06f * sinf(b)), t3_color_hex(0x291828));
  }
  t3_object *shadow = flush();
  if (local) playerShadow = shadow;
  else rivalShadow = shadow;
  parent = (t3_object *)world;
  opacity = 1;
  return body;
}
static void spray(void) {
  material(PUFF);
  opacity = .075f;
  for (int j = 0; j < 16; j++) {
    panel(PT(-.52f, .48f, 0), PT(.52f, .48f, 0), PT(.52f, -.48f, 0), PT(-.52f, -.48f, 0),
          t3_color_hex(0xffda98));
    dust[j] = flush();
  }
  opacity = 1;
}
static float turnProgress(float t) {
  t = fmaxf(0, fminf(1, t));
  return t * t * (3 - 2 * t);
}
static void pose(t3_object *body, float slope, float heading, float spin, float lean) {
  t3_quat q = t3_quat_from_axis_angle(PT(0, 1, 0), heading);
  q = t3_quat_multiply(q, t3_quat_from_axis_angle(PT(1, 0, 0), -slope));
  q = t3_quat_multiply(q, t3_quat_from_axis_angle(PT(0, 1, 0), spin * 6.2831853f));
  t3_object_set_quaternion(body, t3_quat_multiply(q, t3_quat_from_axis_angle(PT(0, 0, 1), lean)));
}
// Recycle a moving belt of grass and loose rock. World-space seeds keep
// every tussock in the same place on retries and camera switches.
enum { PATCHES = 14, METRES = 3 };
static t3_mesh *detail[PATCHES];
static int patchId[PATCHES];
static void patch(int id) {
  int slot = (id + PATCHES) % PATCHES;
  if (detail[slot] && patchId[slot] == id)
    return;
  patchId[slot] = id;
  seed = 0x939a6c1u ^ (unsigned)id * 0x9e3779b9u ^ route * 1753u;
  material(PLAIN);
  for (int i = 0; i < 1150 && n < MAXV - 60; i++) {
    float s = (id + rnd()) * METRES;
    if (voidAt(route, s))
      continue;
    int side = rnd() < .5f ? -1 : 1;
    float rim = edge(route, s), border = margin(s, side);
    bool gravel = i % 8 == 0 || route >= CATHEDRAL;
    float r = rnd();
    float x = side * (gravel ? border * (.15f + 1.43f * sqrtf(r))
                             : border - .09f + (rim - border) * r * r);
    if (fabsf(x) > rim)
      continue;
    float pitch = atanf(elevation(route, s - .5f) - elevation(route, s + .5f));
    P normal = PT(0, cosf(pitch), -sinf(pitch));
    P forward = PT(0, sinf(pitch), cosf(pitch));
    P base = ground(s, x);
    float clump = .48f * sinf(3.83f * s + x * 7) + .32f * cosf(s * 1.31f - x * 4.7f)
                  + .2f * cosf(s * 8.2f + x * 2);
    float light = (.65f + .29f * sinf(.47f * s + x)) * (.9f + .35f * rnd());
    if (gravel) {
      float size = .009f + .053f * r * rnd();
      if (route >= CATHEDRAL && rnd() < .7f)
        continue;
      P peak = add(base, mul(normal, size * .83f));
      P last = add(base, PT(size, 0, 0));
      Tint c = t3_color_hex(route == ICEFALL ? 0xbbdced : route == CATHEDRAL ? 0xc27249 :
                           rnd() < .5f ? 0x88664d : 0xbca688);
      for (int j = 1; j <= 5; j++) {
        float a = 1.256637f * j;
        P b = add(base, add(PT(size * cosf(a), 0, 0), mul(forward, size * sinf(a) * 1.3f)));
        tri(last, peak, b, lit(c, light * (.68f + .48f * cosf(a))));
        last = b;
      }
      continue;
    }
    if (clump < -.4f && rnd() < .67f)
      continue;
    float h = (.075f + .156f * rnd()) * (1 + .61f * clump);
    h *= fminf(1, .32f + 2.1f * (fabsf(x) - border + .09f));
    float sweep = .43f * sinf(s * 1.4f + x * 2) + .28f * clump;
    Tint top = t3_color_hex(route == NARROWS ? 0xffbb48 : rnd() < .09f ? 0xf0d481 :
                            clump > .1f ? 0xa5c256 : 0x8eaf46);
    Tint root = t3_color_hex(route == NARROWS ? 0x603314 : 0x273b10);
    base = add(base, mul(normal, -.028f));
    for (int j = 0; j < 6; j++) {
      float l = h * (.54f + .85f * rnd()), dx = rnd() - .5f;
      P p = add(base, add(PT(dx * .085f, 0, 0), mul(forward, .09f * (rnd() - .5f))));
      P tip = add(p, add(mul(normal, l), add(PT(l * (dx + sweep), 0, 0), mul(forward, l * (rnd() - .5f)))));
      P mid = add(mul(add(p, tip), .5f), mul(normal, .19f * l));
      P w = PT(.005f + .007f * rnd(), 0, 0);
      P thin = mul(w, .64f);
      Tint sun = lit(top, light * (.62f + .6f * rnd()));
      Tint half = lit(sun, .65f);
      vertex(add(p, w), root, 0, 0);
      vertex(add(p, mul(w, -1)), root, 0, 0);
      vertex(add(mid, thin), half, 0, 0);
      vertex(add(mid, thin), half, 0, 0);
      vertex(add(p, mul(w, -1)), root, 0, 0);
      vertex(add(mid, mul(thin, -1)), half, 0, 0);
      vertex(add(mid, mul(thin, -1)), half, 0, 0);
      vertex(add(mid, thin), half, 0, 0);
      vertex(tip, sun, 0, 0);
    }
  }
  int count = n;
  if (!detail[slot]) {
    n = MAXV;
    detail[slot] = (t3_mesh *)flush();
    detail[slot]->base.frustum_culled = false;
  }
  t3_geometry *geo = detail[slot]->geometry;
  geo->draw_count = count;
  detail[slot]->base.visible = count > 0;
  t3_attribute *pos = geo->attributes[T3_ATTR_POSITION], *col = geo->attributes[T3_ATTR_COLOR];
  memcpy(pos->array, xyz, count * sizeof *xyz);
  memcpy(col->array, rgb, count * sizeof *rgb);
  pos->usage = col->usage = T3_DYNAMIC_DRAW;
  pos->version++;
  col->version++;
  n = 0;
}
static void view(void) {
  int w, h;
  cw_drawable_size(&w, &h);
  if (!render) {
    render = cw_render3d_window_renderer(w, h);
    eye = t3_perspective_camera_new(69, 1920.f / 1080, .05f, 6000);
    const char *names[] = {"vista.png", "meadow.png", "soil.png",     "pine.png",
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
    ridge(end);
    forest(end);
    if (route <= TIDEFALL)
      flowers(end);
    clouds(end);
    staticCourse = false;
    racer = bike(false);
    player = bike(true);
    spray();
    memset(detail, 0, sizeof detail);
  }
  for (int j = -2; j < PATCHES - 2; j++)
    patch((int)(g.s / METRES) + j);
  float s = g.s, t = g.rival;
  P p = ground(s, g.x), a = ground(t, .45f * sinf(t * .21f) + (1.18f * fmaxf(0, 1 - fabsf(t - s) / 5)));
  int sector = (int)(t / 45 + .5f);
  float arc = gap(route, sector) ? fmaxf(0, 1 - powf((t - 45 * sector) / 5.5f, 2)) : 0;
  float leanAngle = atanf((elevation(route, t - 1) - elevation(route, t + 1)) * .5f);
  t3_object_set_position(racer, a.x, a.y + arc * 1.25f * cosf(leanAngle),
                         a.z - arc * 1.25f * sinf(leanAngle));
  rivalShadow->visible = arc == 0;
  playerShadow->visible = g.height == 0 && !g.fallTicks;
  float rotation = arc > 0 ? turnProgress((t - 45 * sector + 5.5f) / 11) : 0;
  pose(racer, leanAngle - .18f * arc, (path(route, t - 1) - path(route, t + 1)) * .5f,
       rotation, -.12f * cosf(t * .14f) + .32f * arc);
  for (int j = 0; j < 16; j++) {
    float u = fmodf(g.tick * .033f + j * .0625f, 1);
    float scale = g.phase == SELECT || arc > 0 ? 0 : (.14f + .75f * u) * fminf(1, 5 * (1 - u));
    P d = ground(t - .88f - u * 3.4f, .45f * sinf(t * .21f) + u * cosf(j * 19.67f));
    t3_object_set_position(dust[j], d.x, d.y + .17f + u * .52f, d.z);
    t3_object_set_scale(dust[j], scale, scale, scale);
  }
  float f = g.fallTicks / 60.f;
  float grade = (elevation(route, s) - elevation(route, s + 12)) / 12;
  float pitch = fminf(1.505f, .115f + atanf(.85f * grade) + .058f * g.height);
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
  player->visible = cameraMode != HELMET;
  if (player->visible) {
    float slope = atanf((elevation(route, s - 1) - elevation(route, s + 1)) * .5f);
    float angle = atanf((path(route, s + 1) - path(route, s - 1)) * .5f);
    float jump = g.height * 1.65f;
    float spin = g.spin * turnProgress((g.tick - g.spinStart) / 21.f);
    float px = p.x + (g.missedGap ? 0 : copysignf(7 * f, g.x));
    float py = p.y + jump * cosf(slope) - 12 * f * f;
    float pz = p.z - jump * sinf(slope) - f * 1.9f;
    t3_object_set_position(player, px, py, pz);
    pose(player, slope - .16f * jump + .65f * f, -angle - .08f * g.slide, spin,
         -.32f * g.lean + .4f * sinf(spin * 3.141593f) + f * 2);
    bool close = cameraMode == SHOULDER;
    float back = close ? 2.36f : 5.1f, above = close ? 1.96f : 2.94f;
    float offset = close ? .93f : 0;
    x = px + offset - back * cosf(slope) * sinf(angle);
    y = py + back * sinf(slope) + above * cosf(slope);
    z = pz + back * cosf(slope) - above * sinf(slope);
    float sight = slope + (close ? .055f : .119f);
    facing = .6f * sinf(angle) * cosf(slope) - offset * .16f;
    pitch = sight;
  }
  t3_object_set_position(eye, x, y, z);
  for (unsigned i = 0; i < bandCount; i++) {
    Band *band = &bands[i];
    band->mesh->visible = band->highest > y - 2450 && band->lowest < y + 380;
  }
  float descent = fminf(1, elevation(route, s) / elevation(route, length(route)));
  float zoom = (route == 2 ? 1 : .945f) + .43f * descent * descent;
  t3_object_set_scale(sky, zoom, zoom, 1);
  t3_object_set_position(sky, x - .17f * s, y, p.z);
  float horizontal = player->visible ? facing : facing * cosf(pitch);
  t3_object_look_at(eye, x + horizontal, y - sinf(pitch), z - cosf(pitch));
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
