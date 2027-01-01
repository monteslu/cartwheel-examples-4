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
static t3_camera *eye, *screen;
static t3_scene *resolve;
static t3_render_target *film;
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
  SUIT,
  BIKE,
  JERSEY,
  RIVAL_KIT,
  PLAIN,
  MAXV = 75000
};
static cw_res surface[PLAIN];
static float opacity = 1;
static int n, tex, route = -1;
static P xyz[MAXV];
static Tint rgb[MAXV];
static t3_vec2 uv[MAXV];
#include "daylight.inc"
// Scene-owned batches. Exclude entire bands once the rider has passed
// above their top or they are below the backdrop. Never cull the moving bike.
typedef struct {
  t3_object *mesh;
  float highest, lowest;
} Band;
static Band bands[512];
static unsigned bandCount, signsBegin, signsEnd;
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
    Tint c = daylight(t3_color_hex(col), m, cloudCover(a));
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
// Grass recovers unevenly along the worn margins. Correlated
// patches drive the soil tint, tread width and flattened stems together.
static float regrowth(float s, int side) {
  if (route >= CATHEDRAL)
    return 0;
  float t = s + 91 * route;
  float green = .44f + .31f * sinf(.37f * t + .9f * cosf(.71f * t)) + .21f * cosf(.16f * t + side) +
                .15f * sinf(1.9f * t + side * 2);
  return fminf(1, fmaxf(0, green));
}
static float margin(float s, int side) {
  float cut =
      .08f * sinf(2.17f * s + side) + .065f * cosf(6.33f * s - side) + .051f * sinf(11.13f * s + side * 2.2f);
  float tread = width(s);
  if (route <= TIDEFALL)
    tread *= 1.13f + .24f * sinf(.29f * s + route + .9f * sinf(.12f * s)) + .15f * cosf(.87f * s);
  tread *= 1 - .21f * regrowth(s, side);
  if (route == VERTIGO && s < 148)
    tread *= .66f + .34f * fminf(1, fmaxf(0, (s - 108) / 40));
  return fminf(edge(route, s) * .83f, fmaxf(.21f, tread + cut + side * .11f * sinf(.79f * s)));
}
// Course stations measure progress for gates and physics. Open out the steep
// pitches in world space so the neighbouring slopes remain in view.
static float run(float s) { return courseRun(route, s); }
// Integrate horizontal distance along the heading, keeping the width of
// every cross section perpendicular to the winding centreline.
enum { LEAD_IN = 120, MAX_STATIONS = 3200 };
static P linePoints[MAX_STATIONS];
static float odometer[MAX_STATIONS];
static float wheelDistance(float s) {
  float q = fminf(MAX_STATIONS - 2, fmaxf(0, s + LEAD_IN));
  int i = (int)q;
  return odometer[i] + (q - i) * (odometer[i + 1] - odometer[i]);
}
static float headings[MAX_STATIONS * 4];
static void traceCourse(void) {
  for (int i = 0; i < MAX_STATIONS * 4; i++)
    headings[i] = courseHeading(route, .25f * i - LEAD_IN);
  linePoints[LEAD_IN] = PT(0, 0, 0);
  for (int dir = -1; dir <= 1; dir += 2) {
    for (int i = LEAD_IN + dir; i >= 0 && i < MAX_STATIONS; i += dir) {
      float s = i - LEAD_IN;
      float a = courseHeading(route, s - .5f * dir);
      float d = run(s) - run(s - dir);
      float drop = elevation(route, s) - elevation(route, s - dir);
      odometer[i] = odometer[i - dir] + dir * hypotf(d, drop);
      linePoints[i] = add(linePoints[i - dir], PT(d * sinf(a), 0, -d * cosf(a)));
    }
  }
}
static P centerline(float s) {
  float t = fmaxf(0, fminf(MAX_STATIONS - 2, LEAD_IN + s));
  int i = (int)t;
  return add(mul(linePoints[i], 1 - (t - i)), mul(linePoints[i + 1], t - i));
}
static float bearing(float s) {
  float t = fmaxf(0, fminf(MAX_STATIONS * 4 - 2, 4 * (LEAD_IN + s)));
  int i = (int)t;
  return headings[i] + (t - i) * (headings[i + 1] - headings[i]);
}
static P along(float a, float d) { return PT(d * sinf(a), 0, -d * cosf(a)); }
static P lateral(float a, float d) { return PT(d * cosf(a), 0, d * sinf(a)); }
static P uphillNormal(float s, float pitch) {
  return add(along(bearing(s), sinf(pitch)), PT(0, cosf(pitch), 0));
}
static float bankAngle(float s) { return .24f * sinf(2 * (bearing(s + 4) - bearing(s - 4))); }
static float incline(float s) {
  return atan2f(elevation(route, s - 1) - elevation(route, s + 1), run(s + 1) - run(s - 1));
}
static int mountainSide(void) { return bankSide(route); }
static P ground(float s, float x) {
  float d = fmaxf(0, -x * mountainSide() - .8f);
  float cliff = fmaxf(0, fabsf(x) - edge(route, s));
  float line = x - .12f * sinf(.79f * s);
  float rut = .061f / (1 + 33 * line * line) + .029f / (1 + 230 * (line + .17f) * (line + .17f));
  float rough = fminf(.074f, fabsf(x) * .073f) * sinf(9 * x + 2.5f * s) * cosf(4 * x - 4.8f * s);
  P p = add(centerline(s), lateral(bearing(s), x));
  p.y = elevation(route, s) - bankAngle(s) * x + rough - rut - 4.4f * cliff * cliff -
        d * d * (.084f + .037f * sinf(.44f * s + x) + .006f * x * x) - .013f * cosf(x * 8 + s * .3f);
  // Bench the compacted line into the hillside. The uphill verge rises
  // into the cut, while the downhill shoulder rounds off into the drop.
  p.y += bankRise(s, x * mountainSide());
  return p;
}
#include "mountain.inc"
static void turf(float s, int i, int layer) {
  float rim = edge(route, s);
  int side = i < 0 ? -1 : 1;
  float track = margin(s, side);
  float x = i * track * .25f;
  if (layer == 1)
    x = side * (track + (rim - track) * (abs(i) - 1) * .2f);
  P a = layer >= 2 ? flank(s, side, abs(i) - 6) : ground(s, x);
  // Assign rock UVs after all six vertices are available.
  if (layer == 3) {
    float depth = elevation(route, s) - a.y;
    float wear = .91f + .21f * sinf(2.1f * s + .64f * depth) + .16f * cosf(depth * .39f + s * .78f);
    wear += .18f * sinf(.82f * s + depth * .067f) + .09f * cosf(4.1f * s - depth * .29f);
    vertex(a,
           lit(t3_color_hex(route == CATHEDRAL ? 0xff7840
                            : route == ICEFALL ? 0x93eaff
                                               : 0xabc4e4),
               wear),
           0, 0);
    return;
  }
  if (layer >= 2)
    x = side * hypotf(a.x - centerline(s).x, a.z - centerline(s).z);
  float sun = .93f + .07f * cosf(x * .92f + s * .47f) + .06f * sinf(s * 1.44f - x * 2.4f);
  Tint light = route == 2 ? WHITE : t3_color_hex(route == 1 ? 0xffc388 : 0xddeab8);
  if (route == CATHEDRAL)
    light = (Tint){1.6f, .58f, .26f};
  if (route == ICEFALL)
    light = tex == SOIL ? (Tint){1.25f, 2.3f, 4.5f} : (Tint){1.45f, 2.55f, 4.2f};
  if (route == NARROWS && tex == GRASS)
    light.r *= 1.65f;
  if (tex == SOIL) {
    float wear = fabsf(x - .12f * sinf(.79f * s));
    sun *= (1.04f + .87f / (1 + 12 * wear * wear)) * (abs(i) == 4 ? .54f : 1);
    if (route <= TIDEFALL) {
      float fringe = .0625f * i * i;
      float green = regrowth(s, side);
      float cover = fminf(1, fringe * (.38f + .68f * green) + .14f * green * green);
      light = (Tint){1.24f - .61f * cover, 1.21f + .56f * cover, 1.04f - .47f * cover};
      if (route == NARROWS)
        light.r += .69f * cover;
      sun *= 1 + .12f * sinf(1.7f * s + 4 * x) + .1f * cosf(.51f * s - x);
    }
    vertex(a, lit(light, sun), .45f + x * .51f + .16f * sinf(.66f * s) + .024f * s,
           wheelDistance(s) * .314f + .06f * cosf(2.07f * s + x));
    return;
  } else
    sun *= fmaxf(.42f, 1 - .018f * x * x);
  // Unwrap along the ridge and down its sides even when the trail turns
  // across the valley or the outer wall drops almost vertically.
  float drop = layer == 2 ? ground(s, side * rim).y - a.y : 0;
  float across = x + side * .62f * fabsf(drop);
  // Use surface distance for both axes. On a rising lip, elevation can
  // cancel forward travel and collapse texture coordinates into a line.
  float alongTrack = wheelDistance(s);
  float u = across * .24f + .14f * sinf(.31f * s);
  float v = alongTrack * .17f - .072f * across + .075f * sinf(x * .58f + s * .68f);
  vertex(a, lit(light, sun * 1.19f), u, v);
}
// Crossing foliage planes keep their depth as the rider passes.
static bool castingForest;
static void pine(P base, float size) {
  int tree = (int)(3 * rnd());
  float l = tree / 3.f + .003f, r = l + .327f;
  float angle = rnd() * .8f - .4f;
  float spread = size * (.17f + .10f * rnd());
  float light = .77f + .54f * rnd();
  if (route == CLOUDSPIRE) {
    light *= .32f + .84f * cloudCover(add(base, PT(0, .72f * size, 0)));
    if (castingForest)
      intercept(base, spread, size);
  }
  for (int j = 0; j < 2; j++, angle += 1.57f) {
    P v = PT(cosf(angle) * spread, 0, sinf(angle) * spread);
    P a = add(base, v), b = add(base, mul(v, -1)), h = PT(size * (rnd() - .5f) * .1f, size, 0);
    Tint c = lit(WHITE, light), d = lit(t3_color_hex(0xb7ceaf), light * .56f);
    if (castingForest && route == CLOUDSPIRE) {
      // Split the canopy at the trunk. The side facing away from
      // the sun stays cooler, even when viewed from the valley.
      float facing = dot(v, day.direction) / spread;
      Tint shade = lit(d, .58f);
      for (int side = -1; side <= 1; side += 2) {
        P edge = side < 0 ? a : b;
        float u = side < 0 ? l : r;
        Tint needles = lit(c, 1 + side * .53f * facing);
        vertex(base, shade, (l + r) * .5f, .998f);
        vertex(edge, d, u, .998f);
        vertex(add(edge, h), needles, u, .002f);
        vertex(add(edge, h), needles, u, .002f);
        vertex(add(base, h), c, (l + r) * .5f, .002f);
        vertex(base, shade, (l + r) * .5f, .998f);
      }
      continue;
    }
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
    // Pick a rendered turf triangle. A sample from the analytic slope
    // can sit above the actual bank, especially beside a rock step.
    float row = floorf(4 * s) * .25f;
    if (voidAt(route, row + .125f))
      continue;
    bool bank = i % 2;
    int column = bank ? (int)(rnd() * 6) : (int)(5 * (fabsf(x) - verge) / space);
    if (bank && column >= turfRows(row, side))
      continue;
    P corners[4];
    for (int k = 0; k < 4; k++) {
      float station = row + (k / 2) * .25f;
      int j = column + ((k & 1) == (side > 0));
      float track = margin(station, side);
      corners[k] = bank ? flank(station, side, j)
                        : ground(station, side * (track + (edge(route, station) - track) * j * .2f));
    }
    float u = rnd(), v = 4 * (s - row);
    bool lower = u + v > 1;
    P origin = corners[lower ? 3 : 0];
    P edgeX = t3_vec3_sub(corners[lower ? 2 : 1], origin);
    P edgeS = t3_vec3_sub(corners[lower ? 1 : 2], origin);
    P base = add(origin, add(mul(edgeX, lower ? 1 - u : u), mul(edgeS, lower ? 1 - v : v)));
    P normal = t3_vec3_normalize(cross(edgeX, edgeS));
    if (normal.y < .48f || dot(normal, uphillNormal(s, incline(s))) < .62f)
      continue;
    P foot = add(base, mul(normal, -.032f));
    P tip = add(foot, add(mul(normal, h), PT((rnd() - .5f) * .19f, .04f, 0)));
    P across = mul(t3_vec3_normalize(edgeX), w);
    Tint root = lit(t3_color_hex(0x75923c), .48f),
         light = lit(t3_color_hex(route == 1 ? 0xffcf83 : 0xfff7dc), .92f + .68f * rnd());
    light = daylight(light, normal, cloudCover(base));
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
#include "talus.inc"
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
  // A small stand above the lip catches the sun at the edge of the
  // bowl. The opening between trunks frames the jump from below.
  if (route == CLOUDSPIRE) {
    const float station[] = {3.5f, 8.25f, 9, 11.75f, 36.25f, 37.5f, 57.75f, 61, 62.25f, 76, 78.5f, 79.25f};
    for (unsigned j = 0; j < sizeof station / sizeof station[0]; j++) {
      P base = flank(station[j], 1, 3 + (int)(rnd() * 3));
      pine(add(base, PT(0, -.6f, 0)), 5.4f + rnd() * 4.1f);
    }
  }
  scree(end);
}
#include "range.inc"
#include "course.inc"
static void ridge(int length) {
  for (int j = 0; j < 4; j++) {
    material(j == 0 ? SOIL : j == 3 || route >= CATHEDRAL ? ROCK : GRASS);
    for (int f = -20; f < length * 4; f++) {
      float a = f / 4.f, b = (f + 1) / 4.f;
      if (voidAt(route, (a + b) * .5f))
        continue;
      // Only the flatter shelves hold turf. Follow each shoulder independently.
      int left = 6 + turfRows(a, -1);
      int right = 6 + turfRows(a, 1);
      P smooth = unit(add(uphillNormal(a, incline(a)), lateral(bearing(a), bankAngle(a))));
      for (int i = -12; i < 12; i++) {
        if (j == 0 ? (i < -4 || i >= 4)
                   : (i < -left || i >= right ? 3
                      : i < -6 || i >= 6      ? 2
                      : i >= -1 && i < 1      ? 0
                                              : 1) != j)
          continue;
        turf(a, i, j);
        turf(a, i + 1, j);
        turf(b, i, j);
        turf(b, i, j);
        turf(a, i + 1, j);
        turf(b, i + 1, j);
        if (j == 3)
          rockUV();
        shadePatch(smooth, j == 3 ? .94f : j == 2 ? .78f : j == 1 ? .53f : .38f);
      }
    }
  }
  mountainRange(length);
  gullies(length);
  material(PLAIN);
  // Keep the painted jump cues and flags in their own batches.
  // The finish banner remains visible on a HUD-free run.
  signsBegin = bandCount;
  for (int i = 45; i <= length - 60; i += 45) {
    bool end = i == length - 60;
    if (end) {
      flush();
      signsEnd = bandCount;
    }
    float span = gap(route, i / 45), lip = i - span;
    if (span) {
      // Broken red takeoff line and bright arrows on the approach.
      for (int side = -1; side <= 1; side += 2) {
        for (int arrow = 0; arrow < 3; arrow++) {
          float s = lip - 1.1f - arrow * 1.4f;
          chevron(s, side, arrow == 0);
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
        p.y = elevation(route, i);
      float pitch = incline(lip);
      P up = uphillNormal(lip, pitch);
      // Keep the finish arch clear of the helmet on steep descents.
      // Its clearance is measured normal to the trail, like the fork.
      P a = add(p, mul(up, end ? 5.25f : 1.34f));
      if (end)
        p.y -= 6;
      rod(add(p, PT(0, -.4f, 0)), a, .035f, .027f, 0x182438, 6);
      pennant(a, up, lip, side, span > 0);
      if (end && side == 1)
        for (int j = 0; j < 16; j++)
          for (int k = 0; k < 2; k++) {
            P o = add(a, add(lateral(bearing(lip), -j * .5f), PT(0, -k * .5f, 0)));
            P left = add(o, lateral(bearing(lip), -.5f));
            panel(o, left, add(left, PT(0, -.5f, 0)), add(o, PT(0, -.5f, 0)),
                  t3_color_hex((k + j) % 2 ? 0xffffff : 0x111827));
          }
    }
  }
}
#include "mist.inc"
#include "spray.inc"
#include "shadows.inc"
static float turnProgress(float t) {
  t = fmaxf(0, fminf(1, t));
  return t * t * (3 - 2 * t);
}
#include "cyclist.inc"
static void pose(t3_object *body, float slope, float heading, float spin, float lean) {
  t3_quat q = t3_quat_from_axis_angle(PT(0, 1, 0), heading);
  q = t3_quat_multiply(q, t3_quat_from_axis_angle(PT(1, 0, 0), -slope));
  q = t3_quat_multiply(q, t3_quat_from_axis_angle(PT(0, 1, 0), spin * 6.2831853f));
  t3_object_set_quaternion(body, t3_quat_multiply(q, t3_quat_from_axis_angle(PT(0, 0, 1), lean)));
}
// Recycle a moving belt of grass and loose rock. World-space seeds keep
// every tussock in the same place on retries and camera switches.
enum { PATCHES = 14, METRES = 3 };
#include "contact.inc"
#include "bank.inc"
#include "seep.inc"
#include "erosion.inc"
static t3_mesh *detail[PATCHES];
static int patchId[PATCHES];
static Tint original[PATCHES][MAXV];
static bool shaded[PATCHES];
#include "wind.inc"
static void patch(int id) {
  int slot = (id + PATCHES) % PATCHES;
  if (detail[slot] && patchId[slot] == id &&
      (!pressedThrough[slot] || pressedThrough[slot] <= (g.s - id * METRES) * CONTACT / METRES) &&
      (!stamped[slot] || stamped[slot] <= (g.rival - id * METRES) * CONTACT / METRES)) {
    tyrePrint(id, slot);
    return;
  }
  patchId[slot] = id;
  beginStrip(id);
  stemCount[slot] = 0;
  flexed[slot] = false;
  weatherTread(id);
  material(PLAIN);
  roots(id);
  seed = 0x939a6c1u ^ (unsigned)id * 0x9e3779b9u ^ route * 1753u;
  int samples = route >= CATHEDRAL ? 1150 : TUFTS;
  for (int i = 0; i < samples && n < MAXV - 60; i++) {
    float s = (id + rnd()) * METRES;
    if (voidAt(route, s))
      continue;
    int side = rnd() < .5f ? -1 : 1;
    float rim = edge(route, s), border = margin(s, side);
    bool gravel = i % 14 == 0 || route >= CATHEDRAL;
    float r = rnd();
    float x = side * (gravel ? border * (.15f + 1.43f * sqrtf(r))
                             : border - .09f + (rim - border) * r * (.55f + .45f * r));
    if (fabsf(x) > rim)
      continue;
    float alongStrip = s - id * METRES;
    Footing foot = footing(alongStrip, x);
    P normal = foot.normal, forward = foot.uphill, base = foot.base;
    float clump = .83f * tuftField(2.1f * x, 1.45f * s) + .46f * tuftField(x * 4.13f + s * .61f, s * 3.28f);
    float light = .72f + .39f * rnd();
    float transmission = cloudCover(base);

    if (gravel) {
      float size = .009f + .053f * r * rnd();
      if (route >= CATHEDRAL && rnd() < .7f)
        continue;
      // Loose chips have tilted facets, a fractured cap and an irregular
      // footprint. Expose more of the coarse aggregate at the trail edges.
      float height = size * (.34f + .58f * rnd());
      imprint(alongStrip, x, foot, size * 1.57f, height, transmission);
      float angle = 6.283185f * rnd(), aspect = .46f + .75f * rnd();
      P axis = add(mul(foot.across, cosf(angle)), mul(forward, sinf(angle)));
      P minor = cross(normal, axis);
      Tint c = t3_color_hex(route == ICEFALL     ? 0xbbdced
                            : route == CATHEDRAL ? 0xc27249
                            : rnd() < .48f       ? 0x785841
                                                 : 0xc3a689);
      P peak = add(add(base, mul(normal, height)), mul(axis, size * (rnd() - .5f)));
      P ring[6];
      int count = 4 + (int)(rnd() * 3);
      for (int j = 0; j < count; j++) {
        float a = 6.283185f * (j + .32f * rnd()) / count;
        P radial = add(mul(axis, cosf(a)), mul(minor, aspect * sinf(a)));
        ring[j] = add(add(base, mul(normal, -size * .12f)), mul(radial, size * (.72f + .48f * rnd())));
      }
      for (int j = 0; j < count; j++) {
        P a = ring[j], b = ring[(j + 1) % count];
        P face = unit(cross(t3_vec3_sub(b, a), t3_vec3_sub(peak, a)));
        Tint sun = daylight(lit(c, light), face, transmission);
        vertex(a, lit(sun, .49f), 0, 0);
        vertex(b, lit(sun, .55f), 0, 0);
        vertex(peak, lit(sun, 1.25f), 0, 0);
      }
      continue;
    }
    if (clump < -.4f && rnd() < .67f)
      continue;
    float h = (.061f + .148f * rnd()) * (1 + .52f * clump);
    h *= fminf(1, .32f + 2.1f * (fabsf(x) - border + .09f));
    // Exposed hummocks dry into pale seed grass. The thin outer
    // leaves twist across the slope, while sheltered grass stays lush.
    float dry = turnProgress(.29f + .91f * tuftField(x * .71f + 3, s * .46f) + .17f * clump);
    float sweep = .28f * sinf(s * 1.4f + x * 2) + .28f * clump + .39f * tuftField(x, s * .82f);
    Tint top = t3_color_hex(route == NARROWS ? 0xffbb48
                            : rnd() < .09f   ? 0xf0d481
                            : clump > .1f    ? 0xa5b34f
                                             : 0x789848);
    if (route != NARROWS) {
      top.r *= .78f + .96f * dry;
      top.g *= .95f + .14f * dry;
      top.b *= 1.15f - .37f * dry;
    }
    Tint root = lit(t3_color_hex(route == NARROWS ? 0x603314 : 0x273b10), .57f + .39f * transmission);
    imprint(alongStrip, x, foot, .043f + .19f * h, h * .64f, transmission);
    base = add(base, mul(normal, -.018f));
    stems[slot][stemCount[slot]++] = (GrassStem){
        n, s, x, h, .67f * base.x + .44f * base.z + .48f * clump, normal, mul(forward, -1), {0}, false};
    bool awn = h > .122f && dry > .29f && tuftValue(id, i) > .87f - .13f * dry;
    for (int j = 0; j < 6; j++) {
      float l = h * (.54f + .85f * rnd()), dx = rnd() - .5f;
      if (awn && !j)
        l = h * (1.52f + .5f * dry);
      P p = add(base, add(mul(foot.across, dx * .13f), mul(forward, .09f * (rnd() - .5f))));
      P tip = add(
          p, add(mul(normal, l), add(mul(foot.across, l * (dx + sweep)), mul(forward, l * (rnd() - .5f)))));
      P mid = add(mul(add(p, tip), .5f), mul(normal, .19f * l));
      float twist = .8f * dx + .48f * clump;
      P w = mul(add(foot.across, mul(forward, twist)), .0035f + .0065f * rnd());
      if (awn && !j)
        w = mul(w, .44f);
      P thin = mul(w, .64f);
      P blade = unit(add(normal, lateral(bearing(s), .65f * (dx + sweep))));
      Tint sun = leafLight(lit(top, light * (.76f + .6f * rnd())), blade, transmission);
      sun.g += .034f * transmission;
      // The longer outer leaves arch over short single-triangle blades.
      if (j >= 2) {
        vertex(add(p, w), root, 0, 0);
        vertex(t3_vec3_sub(p, w), root, 0, 0);
        vertex(tip, sun, 0, 0);
        continue;
      }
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
    if (awn) {
      // A breaking panicle catches the low sun. Keep the stem and
      // spikelets in one wind sample so they stay joined as it bends.
      GrassStem *stem = &stems[slot][stemCount[slot] - 1];
      stem->flower = true;
      P start = xyz[stem->first + 8];
      P axis = add(mul(normal, .71f), mul(foot.across, sweep + .24f));
      float length = .055f + .12f * h + .032f * dry;
      Tint husk = leafLight(t3_color_hex(route == NARROWS ? 0xffc473 : 0xdec686), normal, transmission);
      for (int k = 0; k < 7; k++) {
        float f = k / 7.f;
        P a = add(start, mul(axis, length * f));
        P b = add(start, mul(axis, length * (f + .22f)));
        float side = (k & 1) ? -1 : 1;
        P c = add(b, mul(foot.across, side * (.006f + .01f * (1 - f))));
        vertex(a, lit(husk, .59f), 0, 0);
        vertex(c, lit(husk, .93f + .38f * f), 0, 0);
        vertex(add(b, mul(normal, .011f)), husk, 0, 0);
      }
    }
  }
  // Rain washes fine stone out of the rut into little fans along its edges.
  // The smallest fragments sit in the soil with darker, partially buried bases.
  int fans = 7 + (int)(rnd() * 14);
  for (int i = 0; i < fans; i++) {
    float t0 = rnd() * METRES;
    int side = rnd() < .5f ? -1 : 1;
    float fraction = .32f + .72f * rnd(), extent = .035f + .19f * rnd();
    float scale = .009f + .023f * rnd();
    Tint c = t3_color_hex(route == ICEFALL     ? 0xc9dceb
                          : route == CATHEDRAL ? 0xe09a76
                          : rnd() < .5f        ? 0xa88467
                                               : 0x715749);
    int fragments = 5 + (int)(rnd() * 26);
    for (int j = 0; j < fragments && n <= MAXV - 12; j++) {
      float t = t0 + extent * (rnd() + rnd() - 1);
      float s = id * METRES + t;
      if (t < 0 || t >= METRES || voidAt(route, s))
        continue;
      float x = side * margin(s, side) * fraction + .092f * (rnd() + rnd() - 1);
      if (fabsf(x) > edge(route, s))
        continue;
      Footing foot = footing(t, x);
      float r = scale * (.15f + .85f * rnd() * rnd());
      float light = cloudCover(foot.base);
      imprint(t, x, foot, r * 1.35f, r * .63f, light);
      float angle = 6.283185f * rnd();
      P axis = add(mul(foot.across, cosf(angle)), mul(foot.uphill, sinf(angle)));
      P u = mul(axis, r), v = mul(cross(foot.normal, axis), r * (.28f + .62f * rnd()));
      P a = add(foot.base, u), b = add(foot.base, v), d = t3_vec3_sub(foot.base, u),
        e = t3_vec3_sub(foot.base, v);
      P peak = add(foot.base, mul(foot.normal, r * (.28f + .63f * rnd())));
      Tint tone = daylight(lit(c, .66f + .81f * rnd()), foot.normal, light);
      float sun = dot(day.direction, axis) * light * .42f;
      tri(a, b, peak, lit(tone, 1 + sun));
      tri(b, d, peak, lit(tone, .88f - sun));
      tri(d, e, peak, lit(tone, .71f - sun));
      tri(e, a, peak, lit(tone, .78f + sun));
    }
  }
  // Bent stubble on the worn margins. Each tuft starts on the actual
  // dirt triangle and lies progressively flatter towards the wheel rut.
  if (route <= TIDEFALL) {
    for (int i = 0; i < 390 && n <= MAXV - 18; ++i) {
      float t = METRES * rnd(), s = id * METRES + t;
      if (voidAt(route, s))
        continue;
      int side = rnd() < .5f ? -1 : 1;
      float green = regrowth(s, side);
      float fraction = 1.14f - (.21f + .43f * green) * rnd();
      if (rnd() > green + .24f || fraction < .18f)
        continue;
      float x = side * margin(s, side) * fraction;
      Footing foot = footing(t, x);
      float light = cloudCover(foot.base);
      float h = (.018f + .058f * rnd()) * fraction;
      float sweep = .57f * cosf(2.2f * s + x) - .52f * side;
      Tint straw = t3_color_hex(route == NARROWS ? 0xe2ae5d : rnd() < .25f ? 0xcbaf6a : 0x9ea447);
      Tint top = daylight(lit(straw, .74f + .54f * rnd()), foot.normal, light);
      imprint(t, x, foot, .021f, h * .65f, light);
      for (int j = 0; j < 6; ++j) {
        float spread = rnd() - .5f;
        P base = add(foot.base, mul(foot.across, spread * .081f));
        P tip = add(base, mul(add(foot.normal, add(mul(foot.across, spread + sweep),
                                                   mul(foot.uphill, fraction - 1.13f - rnd()))),
                              h * (.41f + .89f * rnd())));
        P half = mul(foot.across, .003f + .006f * rnd());
        vertex(add(base, half), lit(top, .24f), 0, 0);
        vertex(t3_vec3_sub(base, half), lit(top, .32f), 0, 0);
        vertex(tip, top, 0, 0);
      }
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
  memcpy(original[slot], rgb, count * sizeof *rgb);
  shaded[slot] = false;
  pos->usage = col->usage = T3_DYNAMIC_DRAW;
  pos->version++;
  col->version++;
  n = 0;
  finishStrip(id, slot);
  seepStrip(id, slot);
  tyrePrint(id, slot);
  growBank(id, slot);
}
// Sample the same projected silhouette on the grass and loose gravel.
// Restore a patch once when it leaves the shadow, including on retries.
static void shadeGrass(void) {
  for (int slot = 0; slot < PATCHES; slot++) {
    t3_geometry *geo = detail[slot]->geometry;
    t3_attribute *col = geo->attributes[T3_ATTR_COLOR];
    P *v = geo->attributes[T3_ATTR_POSITION]->array;
    Tint *c = col->array;
    if (shaded[slot]) {
      memcpy(c, original[slot], geo->draw_count * sizeof(*c));
      col->version++;
      shaded[slot] = false;
    }
    for (int r = 0; r < 2; r++) {
      Rig *rig = &rigs[r];
      float delta = (r ? g.s : g.rival) - patchId[slot] * METRES;
      if (!rig->shadow->base.visible || delta < -2 || delta > METRES + 2)
        continue;
      t3_material *mat = rig->shadow->materials[0];
      const uint8_t *alpha = (const uint8_t *)mat->map->pixels + 3;
      P origin = rig->body->position;
      bool touched = false;
      for (int i = 0; i < geo->draw_count; i++) {
        P d = PT(v[i].x - origin.x, v[i].y - origin.y, v[i].z - origin.z);
        int x = (int)((.5f + dot(d, shadowX) * .22f) * RES);
        int y = (int)((.5f + dot(d, shadowY) * .22f) * RES);
        if ((unsigned)x >= RES || (unsigned)y >= RES)
          continue;
        uint8_t coverage = alpha[4 * (y * RES + x)];
        if (!coverage)
          continue;
        touched = true;
        float shadow = mat->opacity * coverage / 255.f;
        c[i].r *= 1 - shadow;
        c[i].g *= 1 - .94f * shadow;
        c[i].b *= 1 - .63f * shadow;
      }
      if (touched) {
        col->version++;
        shaded[slot] = true;
      }
    }
  }
}
// The next spur lies across the ravine. Its crest, folded rock walls and
// stands of firs share the same surface so they move together in parallax.
static P spur(float s, float u) {
  float z = run(s);
  float crest = -207 + 64 * cosf(.007f * z) + 35 * sinf(.017f * z) + 11 * sinf(.034f * z);
  float breadth = 35 + 13 * cosf(.029f * z) + 8 * sinf(.079f * z);
  float fluting = sinf(.18f * z + u) + .45f * sinf(.49f * z - 3 * u) + .24f * cosf(1.5f * z);
  float v = fmaxf(0, fabsf(u) - 1);
  float x = crest + breadth * fmaxf(-1, fminf(1, u)) + 4 * fluting + u * v * 1.5f;
  // On the valley side, spread the foot of the buttress into
  // lower spurs instead of ending it on a vertical face.
  float toe = fmaxf(0, -u - 1.32f);
  x -= toe * toe * (62 + 26 * sinf(z * .012f + .8f * u) + 9 * cosf(z * .045f));
  float rise = 29 * sinf(.022f * z + u * .3f) - 17 * cosf(.051f * z + .72f * u);
  float y = elevation(route, s) - 294 + rise + fluting - 13 * u * u - 94 * v * v;
  y += toe * toe * (72 + 14 * sinf(.032f * z + u) + 8 * cosf(.107f * z + u));
  return PT(x, y, centerline(s).z - 184);
}
// Map the middle column onto a footpath along the watershed. Squeeze
// the neighbouring grass columns to meet its edges without an overlay.
static float traverse(float s) {
  float z = run(s);
  return .28f + .24f * sinf(z * .047f + .67f * cosf(z * .093f)) + .13f * cosf(z * .101f);
}
// Shadow the distant watershed under the actual stands. The grid tracks
// the local slope, with one cell per course metre and 32 across the crest.
static float canopy[MAX_STATIONS][33];
static void shadeSpur(float station, float u, float size) {
  int row = (int)station + LEAD_IN;
  float column = 16 + 16 * u - .19f * size;
  for (int i = row - 5; i <= row + 5; i++) {
    if ((unsigned)i >= MAX_STATIONS)
      continue;
    for (int j = 0; j <= 32; j++) {
      float d = (i - row) * (i - row) + (j - column) * (j - column);
      canopy[i][j] = fmaxf(canopy[i][j], .62f * fmaxf(0, 1 - d / (.13f * size * size)));
    }
  }
}
static void spurPoint(float s, int j) {
  float u = j / 10.f;
  if (abs(j) < 10) {
    float offset = traverse(s);
    float half = .034f + .011f * sinf(s * .23f + sinf(.07f * s)) + .006f * cosf(.69f * s + j);
    u = j < 0   ? offset - half + (j + 1) * (1 + offset - half) / 9
        : j > 0 ? offset + half + (j - 1) * (1 - offset - half) / 9
                : offset;
  }
  P a = spur(s, u);
  P along = add(spur(s + .25f, u), mul(spur(s - .25f, u), -1));
  P across = add(spur(s, u + .05f), mul(spur(s, u - .05f), -1));
  P normal = unit(cross(across, along));
  float sun = cloudCover(a);
  float shadow = .79f + .16f * cosf(a.z * .035f + 3 * u) + .11f * sinf(a.x * .088f + a.z * .014f);
  int row = (int)s + LEAD_IN;
  if ((unsigned)row < MAX_STATIONS && fabsf(u) < 1) {
    float x = (u + 1) * 16;
    int i = (int)x;
    shadow *= 1 - (canopy[row][i] * (i + 1 - x) + canopy[row][i + 1] * (x - i));
  }
  Tint c = lit(tex == GRASS ? (Tint){1.18f, 1.19f, .68f} : (Tint){.72f, .85f, .97f}, shadow);
  c = daylight(c, normal, sun);
  if (tex == SOIL) {
    float wear = .88f + .25f * sinf(.21f * s + 1.2f * sinf(.38f * s)) + .09f * cosf(1.17f * s);
    Tint soil = j == 0 ? (Tint){2.45f, 3.18f, 2.53f} : (Tint){.82f, 1.96f, .75f};
    vertex(a, daylight(lit(soil, shadow * wear), normal, sun), .5f + j * .37f, run(s) * .08f);
    return;
  }
  c.b += .055f;
  if (tex == ROCK) {
    float ledge = .64f + .18f * cosf(.17f * a.y + .09f * a.z) + .17f * sinf(.32f * a.x + u);
    c = lit(c, ledge);
    c.g += .052f;
    c.b += .12f;
    vertex(a, c, a.z * .043f + .012f * a.x, a.y * .034f - a.z * .008f);
  } else
    vertex(a, c, a.x * .043f - a.z * .009f, a.z * .042f + a.y * .011f);
}
static void ravine(int end) {
  memset(canopy, 0, sizeof canopy);
  material(PINE);
  seed = 2403921;
  for (int s = -86; s < end; s += 12 + (int)(42 * rnd())) {
    float u = rnd() * 1.3f - .65f;
    float size = 5 + rnd() * 10;
    int count = 13 + (int)(88 * rnd());
    for (int j = 0; j < count; j++) {
      float station = s + rnd() * 16, lateral = u + .55f * (rnd() - .5f);
      if (fabsf(lateral - traverse(station)) < .11f)
        continue;
      P p = spur(station, lateral);
      float height = size * (.47f + .75f * rnd());
      shadeSpur(station, lateral, height);
      pine(add(p, PT(0, -1.4f, 0)), height);
    }
  }
  for (int k = 0; k < 3; k++) {
    material(k == 2 ? SOIL : k ? ROCK : GRASS);
    for (int s = -100; s < end; s += 2)
      for (int j = -34; j < 34; j++) {
        if ((j < -10 || j >= 10 ? 1 : j == -1 || j == 0 ? 2 : 0) != k)
          continue;
        spurPoint(s, j);
        spurPoint(s, j + 1);
        spurPoint(s + 2, j);
        spurPoint(s + 2, j);
        spurPoint(s, j + 1);
        spurPoint(s + 2, j + 1);
      }
  }
}
#include "air.inc"
#include "exposure.inc"
#include "sight.inc"
static void view(void) {
  int w, h;
  cw_drawable_size(&w, &h);
  if (!render) {
    render = cw_render3d_window_renderer(w, h);
    // Average subpixel blade and spoke coverage in linear colour before
    // conversion to the display. The cockpit and HUD draw at native resolution.
    t3_render_target_options options = t3_render_target_options_default();
    options.samples = 4;
    options.type = T3_HALF_FLOAT_TYPE;
    film = t3_render_target_new(w, h, &options);
    // Align the render target with the background texture coordinates.
    film->texture->offset.y = 1;
    film->texture->repeat.y = -1;
    resolve = t3_scene_new();
    screen = t3_orthographic_camera_new(-1, 1, 1, -1, 0, 2);
    t3_object_set_position((t3_object *)screen, 0, 0, 1);
    t3_scene_set_background_texture(resolve, film->texture);
    setupExposure();
    eye = t3_perspective_camera_new(69, 1920.f / 1080, .05f, 6000);
    const char *names[] = {"vista.png",   "meadow.png",   "soil.png",   "pine.png", "puff.png", "dawn.png",
                           "ember.png",   "blossoms.png", "gneiss.png", "tide.png", "mesa.png", "frost.png",
                           "cyclist.png", "mtb.png",      "jersey.png", "rival.png"};
    kit = cw_res_load("ride.bin", CW_RES_BINARY);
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
        ((unsigned[]){0x517484, 0xffb593, 0xadcfe1, 0x98e0e6, 0xffac78, 0xc3def9})[g.route], 60, 2480);
    parent = (t3_object *)world;
    route = g.route;
    day = weather[route];
    day.direction = unit(day.direction);
    material(((int[]){DAWN, EMBER, VISTA, REEF, MESA, FROST})[route]);
    if (route == VERTIGO)
      highPanorama();
    else if (route == CLOUDSPIRE)
      valleyMesh();
    else
      panel(PT(-4680, 2640, -2000), PT(4680, 2640, -2000), PT(4680, -2640, -2000), PT(-4680, -2640, -2000),
            WHITE);
    if (route != VERTIGO)
      sky = flush();
    sky->matrix_auto_update = route != CLOUDSPIRE;
    t3_object_set_rotation(sky, -1.04f, 0, 0);
    int end = length(route) + 60;
    staticCourse = true;
    bandCount = 0;
    traceCourse();
    traceMountain();
    castRidge(end);
    links = 0;
    memset(covers, 0, sizeof covers);
    castingForest = true;
    forest(end);
    castingForest = false;
    ridge(end);
    if (route == CLOUDSPIRE)
      ravine(end);
    if (route <= TIDEFALL)
      flowers(end);
    clouds(end);
    staticCourse = false;
    makeAir();
    racer = bike(false);
    player = bike(true);
    spray();
    memset(detail, 0, sizeof detail);
    memset(meadow, 0, sizeof meadow);
    memset(seep, 0, sizeof seep);
    memset(contact, 0, sizeof contact);
  }
  for (int j = -2; j < PATCHES - 2; j++)
    patch((int)(g.s / METRES) + j);
  float s = g.s, t = g.rival;
  P p = ground(s, g.x), a = ground(t, rivalLine(t, s));
  // Load the front suspension, extend through takeoff, then absorb
  // the landing. Use one phase for the fork, legs, spin and dust.
  float air = rivalAir(route, t);
  float arc = fmaxf(0, 1 - air * air);
  float rotation = turnProgress(.5f + .5f * air);
  float preload = turnProgress(1 - fabsf(air + 1.27f) / .27f);
  float impact = turnProgress((air - 1) * 8) * turnProgress((1.58f - air) * 2.25f);
  float fork = .052f * preload + .09f * impact - .022f * arc;
  float slopeR = incline(t), diveR = atanf(fork / 1.232f);
  bool whip = route != CLOUDSPIRE || t < 90;
  float lift = arc * (route == CLOUDSPIRE && whip ? 3.55f : 1.25f);
  a = add(a, mul(uphillNormal(t, slopeR), lift - .433f * sinf(diveR)));
  t3_object_set_position(rigs[0].front, 0, .372f + fork, -.799f);
  // Roll the bike sideways at the apex, then unwind before contact.
  // Rotate around the combined mass of the rider and frame.
  float rivalBank = -1.6f * bankAngle(t);
  float roll = arc * (.37f + .52f * sinf(3.141593f * rotation));
  float pitchR = slopeR + diveR + arc * (.27f * air - .13f);
  // On the fast lower jumps tuck the rear wheel to one side and
  // straighten out on landing, keeping the rider over the pedals.
  if (!whip) {
    rotation = -.043f * arc;
    roll = -.24f * arc;
  }
  pose(racer, pitchR, -bearing(t), rotation, rivalBank + roll);
  if (arc > 0) {
    P pivot = PT(0, .94f, -.14f);
    P raised = mul(uphillNormal(t, slopeR), .94f);
    P forward = add(along(bearing(t), .14f * cosf(slopeR)), PT(0, -.14f * sinf(slopeR), 0));
    P bias = t3_vec3_sub(add(raised, forward), t3_vec3_apply_quat(pivot, racer->quaternion));
    a = add(a, mul(bias, arc));
  }
  t3_object_set_position(racer, a.x, a.y, a.z);
  float f = g.fallTicks / 60.f;
  float look = route == VERTIGO && s < 120 ? 5 + 7 * turnProgress((s - 75) / 45)
               : route == CLOUDSPIRE       ? 5 + 4 * turnProgress((s - 43) / 5)
                                           : 12;
  float grade = (elevation(route, s) - elevation(route, s + look)) / (run(s + look) - run(s));
  float climb = atanf(fabsf(g.bankRoll) * g.slide * mountainSide() / fmaxf(5, g.speed));
  float pitch = fminf(1.505f, .115f + atanf(.85f * grade) + .058f * g.height);
  if (route == VERTIGO) {
    float reveal = turnProgress((s - 29) / 9) * turnProgress((53 - s) / 11);
    pitch -= reveal * .085f;
  }
  if (route == CLOUDSPIRE) {
    float lip = turnProgress((s - 30) / 7) * turnProgress((47 - s) / 7);
    pitch -= lip * .14f;
    // Let the head lag the fork over the first crest. Follow the broad
    // slope through the transition, keeping the landing in sight.
    if (s > 32 && s < 54) {
      float weight = turnProgress((s - 32) / 8) * turnProgress((54 - s) / 9);
      float broad =
          (elevation(route, s - 4) - elevation(route, s + look + 2)) / (run(s + look + 2) - run(s - 4));
      pitch += weight * (.56f * (atanf(.85f * broad) - atanf(.85f * grade)) - .061f);
    }
  }
  // Keep the rider above the normal to the slope. On a miss, momentum
  // carries the view over the lip as the bike drops away.
  float angle = bearing(s);
  float facing = .35f * angle + .65f * bearing(s + 6) + .035f * g.lean;
  P eyePos = add(p, along(angle, .84f * sinf(pitch) + f * g.speed * .73f));
  eyePos = add(eyePos, lateral(angle, copysignf(9 * f, g.x)));
  float bank = headBank(s) * (cameraMode == HELMET ? 1 : .42f);
  if (cameraMode == HELMET)
    eyePos = add(eyePos, lateral(angle, -.94f * bank));
  float x = eyePos.x, z = eyePos.z;
  float y = p.y + 1.62f + .43f * grade + g.height - f * g.speed * .73f * grade - 6 * f * f;
  if (g.missedGap) {
    // Carry the view into the break without crossing the far wall.
    eyePos = add(add(p, along(angle, .6f + f * .85f)), lateral(angle, g.slide * f * .36f));
    x = eyePos.x;
    z = eyePos.z;
    y = p.y + 1.62f + .43f * grade - f * g.speed * grade * .45f - 13 * f * f;
  }
  pitch += .39f * g.compression - .36f * climb;
  y -= .43f * g.compression + .22f * g.tuck;
  float dive = fminf(1, f);
  pitch += (1.34f - pitch) * dive * dive * (3 - 2 * dive);
  facing += (angle - facing) * dive;
  player->visible = cameraMode != HELMET;
  pedal(&rigs[0], g.rivalCrank, wheelDistance(t));
  // Keep casting the bike shadow in helmet view, even with the mesh hidden.
  {
    pedal(&rigs[1], g.crank, wheelDistance(s));
    t3_object_set_rotation(rigs[1].rear, (g.lockedDistance - wheelDistance(s)) / .372f, 0, 0);
    float slope = incline(s);
    // Pitch the sprung frame around the rear contact patch. Counter the
    // rotation at the front hub to keep its tyre on the trail.
    float diveAngle = atanf(g.compression / 1.232f);
    float jump = g.height * 1.65f - .433f * sinf(diveAngle);
    t3_object_set_position(rigs[1].front, 0, .372f + g.compression, -.799f);
    float spin = g.spin * turnProgress((g.tick - g.spinStart) / 21.f);
    P bikePos = add(p, along(angle, jump * sinf(slope) + f * 1.9f));
    if (!g.missedGap)
      bikePos = add(bikePos, lateral(angle, copysignf(7 * f, g.x)));
    float px = bikePos.x;
    float py = p.y + jump * cosf(slope) - 12 * f * f;
    float pz = bikePos.z;
    t3_object_set_position(player, px, py, pz);
    pose(player, slope - climb + diveAngle - .16f * g.height * 1.65f + .65f * f, -angle - .08f * g.slide,
         spin, .62f * g.bankRoll - .25f * g.lean - bankAngle(s) + .4f * sinf(spin * 3.141593f) + f * 2);
    if (g.drift) {
      // Yaw in the slope plane before leaning. Rotating around the
      // leaned seat tube would lever the back tyre off the ground.
      P pivot = PT(0, g.compression, -.799f);
      P axis = t3_vec3_apply_quat(pivot, player->quaternion);
      pose(player, slope - climb + diveAngle, -angle - .08f * g.slide, -.61f * g.drift / 6.2831853f,
           .62f * g.bankRoll - .25f * g.lean - bankAngle(s));
      P delta = difference(axis, t3_vec3_apply_quat(pivot, player->quaternion));
      t3_object_set_position(player, px + delta.x, py + delta.y, pz + delta.z);
    }
    if (g.kick) {
      // Rotate about the rider's centre of mass, keeping the flight path
      // continuous. The bank flattens before tyre contact.
      P pivot = PT(0, .91f, -.17f);
      P axis = t3_vec3_apply_quat(pivot, player->quaternion);
      t3_quat yaw = t3_quat_from_axis_angle(PT(0, 1, 0), 1.29f * g.kick);
      float turn = turnProgress(g.height / .51f) * g.kick;
      t3_quat roll = t3_quat_from_axis_angle(PT(0, 0, 1), -.83f * turn);
      t3_object_set_quaternion(player, t3_quat_multiply(player->quaternion, t3_quat_multiply(yaw, roll)));
      P correction = difference(axis, t3_vec3_apply_quat(pivot, player->quaternion));
      t3_object_set_position(player, px + correction.x, py + correction.y, pz + correction.z);
    }
    if (g.frontLift > 0) {
      P rear = PT(0, .372f, .433f);
      P axle = t3_vec3_apply_quat(rear, player->quaternion);
      t3_quat pitchUp = t3_quat_from_axis_angle(PT(1, 0, 0), .66f * g.frontLift);
      t3_object_set_quaternion(player, t3_quat_multiply(player->quaternion, pitchUp));
      P delta = difference(axle, t3_vec3_apply_quat(rear, player->quaternion));
      t3_object_set_position(player, px + delta.x, py + delta.y, pz + delta.z);
    }
    if (player->visible) {
      bool close = cameraMode == SHOULDER;
      float back = close ? 2.74f : 4.45f, above = close ? 1.96f : 2.94f;
      float offset = (close ? -.84f * mountainSide() : 0) - .87f * g.bankRoll;
      // Ease out over the drop to show the front axle rising in profile.
      float reveal = turnProgress(g.frontLift / .84f);
      offset -= (close ? 1.68f : 2.1f) * reveal * mountainSide();
      above -= .44f * reveal + .31f * g.tuck;
      offset -= .72f * g.drift;
      back += .33f * fabsf(g.drift);
      bool intro = cw_shell_screen_now() == CW_SHELL_TITLE && !demo;
      if (intro) {
        // Slide in from the valley, leaving the menu clear of the bike.
        float ease = turnProgress(titleTicks / 300.f);
        back = 3.24f - .94f * ease;
        above = 2.04f - .46f * ease;
        offset = -2.33f + .63f * ease;
      }
      eyePos = add(bikePos, lateral(angle, offset));
      eyePos = add(eyePos, along(angle, above * sinf(slope) - back * cosf(slope)));
      x = eyePos.x;
      z = eyePos.z;
      y = py + back * sinf(slope) + above * cosf(slope);
      // Leave both wheels in shot at full extension, including a spin.
      float sight = slope + (close ? .127f : .154f) + .047f * g.height;
      facing = angle + .16f * (bearing(s + 6) - angle) - offset * .16f;
      facing += mountainSide() * reveal * (close ? .28f : .105f);
      if (intro)
        facing = angle + .075f;
      pitch = sight;
    }
  }
  // Follow the washout out of the mountain. The chase camera otherwise
  // drops below the intact approach and looks through the back of the road.
  if (g.missedGap && f > .08f) {
    float pull = turnProgress((f - .08f) / .38f);
    float away = -mountainSide();
    float center = 45 * floorf((s + 22.5f) / 45);
    float direction = bearing(center);
    P chute = add(centerline(center), lateral(direction, away * (1 + 4.5f * f)));
    x += (chute.x - x) * pull;
    z += (chute.z - z) * pull;
    y += (p.y + 1.5f - 8 * f * f - y) * pull;
    facing += (direction + away * 1.52f - facing) * pull;
    pitch += (.74f + .2f * f - pitch) * pull;
  }
  float zoom = replay && longLens ? 1.58f : 1;
  if (eye->zoom != zoom) {
    eye->zoom = zoom;
    t3_camera_update_projection_matrix(eye);
  }
  if (replay) {
    // Orbit in the plane of the grade. Raise the lens as it crosses
    // the uphill bank and sight the waist, even in a spin or whip.
    float inclineAngle = incline(s);
    P normal = uphillNormal(s, inclineAngle);
    P target = add(player->position, mul(normal, .94f));
    P back = add(along(angle, -cosf(inclineAngle)), PT(0, sinf(inclineAngle), 0));
    P arm = add(mul(back, cosf(orbitYaw)), lateral(angle, sinf(orbitYaw)));
    float uphill = fmaxf(0, mountainSide() * sinf(orbitYaw));
    P lens = add(target, mul(add(arm, mul(normal, .16f + .55f * uphill * uphill)), orbitRange));
    x = lens.x;
    y = lens.y;
    z = lens.z;
    P ray = difference(target, lens);
    facing = atan2f(ray.x, -ray.z);
    pitch = atan2f(-ray.y, hypotf(ray.x, ray.z));
    bank = 0;
  }
  t3_object_set_position(eye, x, y, z);
  racer->visible = !(g.freeride || (g.phase == SELECT && mode));
  if (!racer->visible)
    rigs[0].shadow->base.visible = rigs[0].ambient->base.visible = false;
  else
    relight(&rigs[0], g.rivalCrank, t, PT(x, y, z), true);
  relight(&rigs[1], g.crank, s, PT(x, y, z), !g.fallTicks);
  windGrass();
  shadeGrass();
  for (int i = 0; i < PATCHES; ++i)
    skyReflection(i, fabsf(s - (patchId[i] + .5f) * METRES), PT(x, y, z));
  for (unsigned i = 0; i < bandCount; i++) {
    Band *band = &bands[i];
    band->mesh->visible = !(hideDisplay && i >= signsBegin && i < signsEnd) && band->highest > y - 2450 &&
                          band->lowest < y + 380;
  }
  float descent = fminf(1, elevation(route, s) / elevation(route, length(route)));
  P forward = add(along(facing, cosf(pitch)), PT(0, -sinf(pitch), 0));
  t3_object_look_at(eye, x + forward.x, y + forward.y, z + forward.z);
  if (route != CLOUDSPIRE)
    t3_object_set_quaternion(sky, eye->base.quaternion);
  P level = lateral(facing, 1);
  vista(PT(x, y, z), level, cross(level, forward), pitch, facing, bank, descent);
  t3_object_set_quaternion(
      eye, t3_quat_multiply(eye->base.quaternion, t3_quat_from_axis_angle(PT(0, 0, 1), bank)));
  helmetWheel->visible = cameraMode == HELMET;
  if (helmetWheel->visible)
    cockpit(angle, facing, pitch, incline(s));
  P right = t3_vec3_apply_quat(PT(1, 0, 0), eye->base.quaternion);
  P up = cross(right, forward);
  scatter(right, up);
  lightAir(PT(x, y, z), forward, right, up);
  t3_renderer_reset_bindings(render);
  t3_renderer_set_size(render, w, h);
  cw_render3d_window_target(render);
  t3_render_target_set_size(film, w, h);
  t3_renderer_set_render_target(render, film);
  t3_renderer_render(render, world, eye);
  t3_renderer_set_render_target(render, NULL);
  t3_renderer_reset_bindings(render);
  cw_render3d_window_target(render);
  exposeTrail(PT(x, y, z), forward, right, up, angle, facing, pitch);
  t3_renderer_render(render, resolve, screen);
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
    t3_release(resolve);
    t3_release(screen);
    t3_release(film);
    cw_res_release(kit);
    t3_renderer_destroy(render);
  }
}
