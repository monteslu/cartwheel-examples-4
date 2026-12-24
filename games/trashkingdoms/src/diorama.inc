// The board lives in XZ. Scale depth by the camera pitch so every world
// position on the playing plane stays registered to view() as the camera dips.
#include "cartwheel/platform.h"
#include "cartwheel/render3d.h"
#include "three.h"
#include <stdlib.h>
typedef t3_vec3 Geo;
typedef t3_color Pigment;
#define TAU3 6.28318531f
#define RGB t3_color_hex
static t3_renderer *stageRenderer;
static t3_camera *lens;
static t3_scene *boardScene;
static t3_geometry *stream; // borrowed from the current board scene
static uint32_t boardTriangles, boardSkipped;
static int districtId = -1;
static unsigned rng3;
static float rnd3(void) {
  rng3 ^= rng3 << 13;
  rng3 ^= rng3 >> 17;
  rng3 ^= rng3 << 5;
  return (rng3 >> 8) * (1.f / 16777216);
}
static Pigment shade3(Pigment c, float f) { return (Pigment){c.r * f, c.g * f, c.b * f}; }
static Pigment tint3(Pigment a, Pigment b, float t) {
  return (Pigment){a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t};
}
typedef struct {
  unsigned lawn, light, path, river, foam, leaf, bloom, roof, wall;
} Palette;
static const Palette districts[] = {
    {0x22704a, 0x9cc445, 0xe9b071, 0x04618a, 0x56ffe4, 0x16855b, 0xff6740, 0xb33c2c, 0xffdc94},
    {0x0a514a, 0x67bf79, 0x97869c, 0x0944aa, 0x58faff, 0x036c61, 0xfa78cf, 0x743ac1, 0xffbf62},
    {0xa24c28, 0xf4ae3b, 0xf7cc93, 0x252076, 0xa3a4ff, 0xca3721, 0xffae17, 0xa32440, 0xffe6ad},
    {0x5a8234, 0xe7c242, 0xcf7850, 0xe86610, 0xfff58c, 0x56761b, 0xff4e47, 0xd63523, 0xffce49},
    {0x508fcc, 0xf1ffff, 0x9fbcdb, 0x073183, 0x57faff, 0x106186, 0xff335b, 0xd8273e, 0xc3efff},
    {0x52347c, 0xb390d6, 0xf0b9c6, 0x18155f, 0x43eaff, 0x35cfde, 0xfe68bc, 0x7f47c6, 0xffbb36}};
static Palette pal;
enum { CHUNK3 = 48000 };
static Geo pos3[CHUNK3];
static Pigment col3[CHUNK3];
static int count3;
static t3_geometry *submit3(bool dynamic) {
  t3_geometry *geo = t3_geometry_new();
  t3_attribute *positions = t3_attribute_new(T3_FLOAT32, pos3, count3, 3);
  t3_attribute *colors = t3_attribute_new(T3_FLOAT32, col3, count3, 3);
  if (dynamic)
    positions->usage = colors->usage = T3_DYNAMIC_DRAW;
  t3_geometry_set_attribute(geo, T3_ATTR_POSITION, positions);
  t3_geometry_set_attribute(geo, T3_ATTR_COLOR, colors);
  t3_release(positions);
  t3_release(colors);
  t3_material *mat = t3_mesh_basic_material_new(0xffffff);
  mat->vertex_colors = true;
  mat->side = T3_DOUBLE_SIDE;
  t3_mesh *mesh = t3_mesh_new(geo, mat);
  // Heights change every frame on the river. Its initial bounds can be stale.
  mesh->base.frustum_culled = !dynamic;
  t3_object_add((t3_object *)boardScene, mesh);
  t3_release(mesh);
  t3_release(mat);
  t3_release(geo);
  count3 = 0;
  return geo;
}
static void facet(Geo a, Geo b, Geo c, Pigment ca, Pigment cb, Pigment cc) {
  if (count3 == CHUNK3)
    submit3(false);
  pos3[count3] = a;
  col3[count3++] = ca;
  pos3[count3] = b;
  col3[count3++] = cb;
  pos3[count3] = c;
  col3[count3++] = cc;
}
static void panel3(Geo a, Geo b, Geo c, Geo d, Pigment low, Pigment high) {
  facet(a, b, c, low, low, high);
  facet(a, c, d, low, high, high);
}
static Geo pt3(float x, float y, float h) { return (Geo){x, h, y}; }
// Lathed silhouettes with individual lit facets, feet in cool shade.
static void lathe(float x, float y, float h, float rx, float ry, float top, float rise, int sides,
                  unsigned color) {
  Pigment base = RGB(color);
  Geo a = pt3(x + rx, y, h), d = pt3(x + rx * top, y, h + rise);
  for (int i = 1; i <= sides; i++) {
    float ang = i * TAU3 / sides, u = cosf(ang), v = sinf(ang);
    Geo b = pt3(x + rx * u, y + ry * v, h), c = pt3(x + rx * u * top, y + ry * v * top, h + rise);
    float sun = .72f - .42f * cosf(ang - .5f * TAU3 / sides) + .13f * v;
    Pigment side = shade3(base, sun);
    panel3(a, b, c, d, tint3(shade3(side, .46f), RGB(0x30144d), .15f), side);
    if (top > 0)
      facet(c, d, pt3(x, y, h + rise), base, base, shade3(base, 1.45f));
    a = b;
    d = c;
  }
}
static void block3(float x, float y, float h, float w, float depth, float rise, unsigned color) {
  float l = x - w / 2, r = x + w / 2, b = y + depth / 2, t = y - depth / 2;
  Geo a = pt3(l, t, h + rise), c = pt3(r, b, h + rise), d = pt3(l, b, h + rise);
  Pigment p = RGB(color);
  panel3(pt3(l, b, h), pt3(r, b, h), c, d, shade3(p, .35f), shade3(p, .83f));
  panel3(d, c, pt3(r, t, h + rise), a, p, shade3(p, 1.27f));
}
static float bank3(float y) { return 6 * sinf(.022f * y) + 4 * cosf(.051f * y); }
static float road3(float x, float y) {
  float u = x < 940 ? x : 1880 - x;
  float bend = 34 * sinf(u * .0105f + g.chapter) * sinf((u - 845) * .0062f);
  return fminf(fabsf(y - 515 - bend), fminf(fabsf(y - 176 + bend), fabsf(y - 824 - bend * .8f)));
}
static Pigment earth3(float x, float y) {
  float f = .49f + .18f * sinf(x * .033f + y * .017f) + .17f * cosf(y * .041f - x * .009f) +
            .15f * sinf(x * .012f - y * .027f) + rnd3() * .1f;
  Pigment p = tint3(RGB(pal.lawn), RGB(pal.light), f);
  float track = fminf(road3(x, y), fabsf(x - (x < 940 ? 305 : 1570) - 45 * sinf(y * .018f)) + 8);
  float mix = fminf(1, fmaxf(0, (36 - track + rnd3() * 8) * .085f));
  p = tint3(p, RGB(pal.path), mix * .9f);
  for (int i = 0; i < 6; i++) {
    float dx = x - sites[i].x - 19, dy = y - sites[i].y;
    float d = dx * dx + dy * dy * 1.5f;
    if (d < 13500)
      p = shade3(p, .31f + .69f * d / 13500);
  }
  return shade3(p, .78f + .3f * rnd3());
}
static void ground3(void) {
  enum { N = 90 };
  for (int side = 0; side < 2; side++) {
    Geo prev[N + 1] = {0};
    Pigment ink[N + 1] = {0};
    for (int j = 0; j <= 116; j++) {
      Geo west = {0}, nw = {0};
      Pigment pw = {0}, pn = {0};
      for (int i = 0; i <= N; i++) {
        float y = j * 10 - 40 + (rnd3() - .5f) * 7;
        float x = (side ? 1035 : 845) + bank3(y) + (side ? 1 : -1) * (i * 10 + (i ? rnd3() * 6 - 3 : 0));
        Geo v = pt3(x, y, 0);
        Pigment p = earth3(x, y);
        if (j && i) {
          facet(west, nw, v, pw, pn, p);
          facet(nw, prev[i], v, pn, ink[i], p);
        }
        if (j && !i) {
          Geo a = prev[i], b = v;
          a.y = b.y = -20;
          panel3(a, b, v, prev[i], RGB(0x201337), shade3(p, .56f));
        }
        nw = prev[i];
        pn = ink[i];
        prev[i] = west = v;
        ink[i] = pw = p;
      }
    }
  }
}
// Stagger hand-cut stones along each bend. Break up the verges with
// shallow chips and leave bare earth between patches of paving.
static void pavement3(void) {
  for (int lane = 0; lane < 3; lane++) {
    for (int row = -2; row <= 2; row++) {
      float x = -15 + rnd3() * 10;
      while (x < 1920) {
        float w = 8 + rnd3() * 13;
        x += w;
        if (fabsf(x - 940) < 128 || rnd3() < (abs(row) == 2 ? .57f : .08f))
          continue;
        float u = x < 940 ? x : 1880 - x;
        float bend = 34 * sinf(u * .0105f + g.chapter) * sinf((u - 845) * .0062f);
        float y = ((float[]){176, 515, 824})[lane] +
                  (lane == 1   ? 1
                   : lane == 2 ? .8f
                               : -1) *
                      bend +
                  row * 10 + rnd3() * 3;
        float a = w * .43f, b = 3 + rnd3() * 2;
        Pigment c = tint3(RGB(pal.path), RGB(pal.wall), rnd3() * .24f);
        c = shade3(c, .57f + rnd3() * .56f);
        Geo p = pt3(x - a, y - b * .44f, .27f);
        for (int j = 1; j <= 6; j++) {
          float k = TAU3 * j / 6 + 3.56f;
          Geo q = j == 6 ? pt3(x - a, y - b * .44f, .27f)
                         : pt3(x + cosf(k) * a * (.86f + rnd3() * .19f), y + sinf(k) * b, .28f);
          facet(p, q, pt3(x, y, .51f), c, c, shade3(c, 1.24f));
          if (j >= 3) {
            Geo l = p, r = q;
            l.z += .94f;
            r.z += .94f;
            l.y = r.y = .1f;
            panel3(l, r, q, p, shade3(c, .43f), shade3(c, .69f));
          }
          p = q;
        }
      }
    }
  }
}
static void wild3(void) {
  for (int i = 0; i < 1450; i++) {
    float cx = rnd3() * 1920, cy = rnd3() * 1080;
    if (fabsf(cx - 940) < 108 || road3(cx, cy) < 32)
      continue;
    float r = 5 + rnd3() * 24;
    bool bloom = rnd3() < .18f;
    for (int j = 0; j < 13; j++) {
      float x = cx + r * (rnd3() * 2 - 1), y = cy + r * (rnd3() * 1.34f - .67f);
      float w = 1 + rnd3() * 2.7f, h = 2 + rnd3() * 8, dx = rnd3() * 9 - 4;
      Pigment root = shade3(RGB(pal.lawn), .57f), leaf = tint3(RGB(pal.leaf), RGB(pal.light), rnd3());
      facet(pt3(x, y, .13f), pt3(x + w, y + .6f, .13f), pt3(x + dx, y - 1, h), root, leaf,
            shade3(leaf, 1.42f));
      if (bloom && j % 3 == 0) {
        unsigned petals = (i % 3) ? pal.bloom : 0xfffba2;
        lathe(x + dx, y - 1, h, 2, 2, .8f, 1.8f, 5, petals);
      }
    }
  }
}
static void crossings3(void) {
  for (int i = 0; i < 3; i++) {
    float y = (float[]){176, 515, 824}[i];
    unsigned beam = g.chapter == FREEZE ? 0x36568e : g.chapter == LUNA ? 0x422164 : 0x71372a;
    block3(940, y, 0, 256, 89, 4, beam);
    float x = 814;
    while (x < 1066) {
      float w = fminf(1066 - x, 11 + rnd3() * 9);
      block3(x + w * .5f, y, 4, w - 1, 82 + rnd3() * 5, 2, rnd3() < .5f ? pal.path : pal.wall);
      if (w > 5) {
        for (int j = 0; j < 6; j++) {
          float xx = x + 2 + rnd3() * (w - 4), yy = y + rnd3() * 58 - 32;
          Pigment line = tint3(RGB(beam), RGB(pal.path), .5f + rnd3() * .34f);
          facet(pt3(xx, yy, 6.12f), pt3(xx + 1, yy + 2, 6.12f), pt3(xx + .52f, yy + 4 + rnd3() * 12, 6.12f),
                line, line, line);
        }
        for (int k = -1; k <= 1; k += 2)
          lathe(x + w / 2, y + k * 34, 6, 1.6f, 1.6f, .8f, .8f, 6, 0x633739);
      }
      x += w;
    }
    for (int k = -1; k <= 1; k += 2) {
      float rail = y + k * 44;
      for (int j = 0; j < 4; j++) {
        block3(847 + j * 62, rail, 7, 52, 3, 3, beam);
        for (int m = -1; m <= 1; m += 2)
          block3(847 + j * 62 + m * 12, rail, 9, 3, 4, 7, 0xe8a035);
      }
      block3(940, rail, 14, 255, 5, 6, beam);
      block3(940, rail, 20, 255, 4, 1, 0xffc052);
      for (int j = 0; j <= 4; j++) {
        float px = 816 + j * 62;
        lathe(px, rail, 3, 6, 6, .9f, 23, 6, beam);
        lathe(px, rail, 26, 7, 7, .6f, 4, 6, 0xffbc48);
        if (!j || j == 4) {
          lathe(px, rail, 30, 5, 5, 1, 10, 6, 0xfff4a1);
          lathe(px, rail, 40, 9, 9, 0, 7, 6, pal.roof);
        }
      }
    }
  }
}
static void orchard3(void) {
  for (int i = 0; i < 3400; i++) {
    float x = rnd3() * 1920, y = rnd3() * 1080, d = fabsf(x - 940 - bank3(y));
    if (d < 103)
      continue;
    float r = rnd3() * 2 + 1;
    if (road3(x, y) < 34) {
      lathe(x, y, .06f, r * 1.8f, r, .65f, .55f, 5, rnd3() < .5f ? pal.path : 0xffdeae);
      continue;
    }
    if (i % 3 == 0) {
      for (int j = 0; j < 4; j++) {
        Geo a = pt3(x + rnd3() * 6, y + rnd3() * 4, 0), b = a, c = a;
        b.x += 2;
        c.y += 3 + rnd3() * 7;
        c.x += rnd3() * 7 - 2;
        facet(a, b, c, RGB(pal.lawn), RGB(pal.leaf), RGB(pal.light));
      }
    } else if (i % 5 == 0) {
      lathe(x, y, 0, r, r, .55f, r, 5, rnd3() < .6f ? pal.bloom : 0xfff1b8);
    }
  }
  for (int i = 0; i < 680; i++) {
    float x = rnd3() * 1920, y = rnd3() * 1100;
    if (i < 132) {
      y = rnd3() * 1080;
      x = 940 + bank3(y) + (i % 2 ? 1 : -1) * (88 + rnd3() * 30);
    }
    float d = fabsf(x - 940);
    if (d < 78 || road3(x, y) < 55)
      continue;
    bool far = true;
    for (int j = 0; j < 6; j++)
      if (hypotf(x - sites[j].x, y - sites[j].y) < 125)
        far = false;
    if (!far)
      continue;
    float r = 6 + rnd3() * 23;
    if (d < 124) {
      float rise = 13 + rnd3() * r * .55f;
      lathe(x, y, -13, r, r * .74f, .43f + rnd3() * .37f, rise, 5 + i % 4,
            rnd3() < .5f ? 0x716182 : 0x50546a);
      for (int chip = 0; chip < 3; chip++) {
        float w = r * (.18f + rnd3() * .33f);
        lathe(x + r * (rnd3() * 2 - 1), y + r * (rnd3() * 2 - 1), -11, w, w * .83f, .54f, 7 + rnd3() * 8, 6,
              chip ? 0x716476 : 0x39354f);
      }
      continue;
    }
    if (x > 125 && x < 1795 && y > 75 && y < 955 && rnd3() < .67f)
      continue;
    lathe(x + r * .47f, y + 4, .08f, r * 1.24f, r * .81f, .88f, .2f, 9, pal.lawn);
    if (g.chapter == LUNA) {
      for (int j = 0; j < 3; j++)
        lathe(x + rnd3() * r, y + rnd3() * r, 0, r * .46f, r * .46f, 0, r * (1 + rnd3() * 2), 5,
              j ? pal.leaf : pal.bloom);
    } else {
      lathe(x, y, 0, r * .2f, r * .2f, .56f, r * 2, 6, 0x663535);
      if (g.chapter == FREEZE) {
        for (int j = 0; j < 3; j++) {
          float w = r * (1.2f - j * .23f);
          lathe(x, y, r * (.75f + j * .91f), w, w, 0, w * 2.2f, 8, pal.leaf);
          lathe(x, y, r * (1.22f + j * .91f), w * .84f, w * .84f, 0, w * 1.98f, 8,
                g.chapter == FREEZE ? 0xe3fdff : pal.light);
        }
      } else {
        unsigned color = rnd3() < .18f ? pal.bloom : pal.leaf;
        for (int j = 0; j < 5; j++) {
          float xx = x + r * cosf(2.4f * j) * .61f, yy = y + r * sinf(2.4f * j) * .66f,
                h = r * (1.22f + j * .24f), w = r * (.59f + rnd3() * .38f);
          lathe(xx, yy, h, w, w, .79f, w * .76f, 7, color);
          for (int k = 0; k < 5; k++) {
            float a = rnd3() * TAU3;
            float rr = w * (.27f + rnd3() * .34f);
            lathe(xx + .74f * w * cosf(a), yy + .74f * w * sinf(a), h + w * .31f, rr, rr, .3f, rr * 1.28f, 6,
                  k ? color : pal.light);
          }
          lathe(xx, yy, h + w * .76f, w * .79f, w * .79f, .35f, w * .43f, 7, color);
        }
      }
    }
  }
}
static void porthole3(float x, float y, float h, float radius, unsigned rim, unsigned glass) {
  for (int i = 0; i < 24; i++) {
    float a = i * TAU3 / 24, b = (i + 1) * TAU3 / 24;
    Geo p = pt3(x + radius * cosf(a), y, h + radius * sinf(a)),
        q = pt3(x + radius * cosf(b), y, h + radius * sinf(b));
    Geo u = pt3(x + radius * .8f * cosf(a), y + 2, h + radius * .8f * sinf(a)),
        v = pt3(x + radius * .8f * cosf(b), y + 2, h + radius * .8f * sinf(b));
    panel3(p, q, v, u, shade3(RGB(rim), .45f), shade3(RGB(rim), 1.15f + .65f * sinf(a)));
    facet(u, v, pt3(x, y + 1, h), shade3(RGB(glass), 1 - .67f * sinf(a)),
          shade3(RGB(glass), 1 - .67f * sinf(b)), RGB(0x141c42));
  }
}
static void spire3(float x, float y, float w, float h, unsigned roof) {
  lathe(x, y, 0, w, w, .88f, h, 10, pal.wall);
  for (int j = 1; j <= 3; j++)
    lathe(x, y, h * j / 3 - 5, w, w, 1, 5, 10, 0x683345);
  for (int i = -1; i <= 1; i++) {
    float xx = x + i * w * .52f, yy = y + w * (i ? .82f : .963f);
    block3(xx, yy, h * .39f, w * .28f, 4, h * .2f, 0x39243b);
    block3(xx, yy + 2, h * .42f, w * .14f, 3, h * .14f, 0xffe77c);
  }
  lathe(x, y, h, w * 1.22f, w * 1.22f, .54f, w, 10, roof);
  lathe(x, y, h + w, w * .66f, w * .66f, 0, w, 10, roof);
  lathe(x, y, h + 2 * w, 3, 3, 1, 18, 6, 0xffc452);
  block3(x + 10, y, h + 2 * w + 7, 20, 2, 10, roof);
}
static void borough3(void) {
  const unsigned gold = 0xffb841, iron = 0x382a49, red = 0xce2437;
  for (int i = 0; i < 6; i++) {
    float x = sites[i].x + (i == 5 ? 40 : i % 2 ? 37 : -34), y = sites[i].y - 14;
    float r = i == 5 ? 97 : i == 4 ? 78 : 55;
    lathe(x, y, 0, r, r * .77f, .94f, 10, 12, iron);
    lathe(x, y, 10, r * .94f, r * .72f, .96f, 4, 12, gold);
    if (i == 4) {
      spire3(x - 49, y, 25, 72, 0x176bba);
      spire3(x + 49, y, 25, 82, 0x176bba);
      block3(x, y, 14, 73, 59, 51, pal.wall);
      block3(x, y + 31, 14, 26, 4, 35, iron);
      for (int j = -2; j <= 2; j++)
        block3(x + 14 * j, y + 23, 65, 9, 11, 12, pal.wall);
      // Vary the silhouettes as well as the trim. The named outposts
      // should be recognisable from the opposite bank with labels hidden.
    } else if (i == 0 && g.chapter == CANAL) {
      lathe(x, y, 14, 44, 38, 1, 20, 16, 0xd6752d);
      lathe(x, y, 34, 47, 40, 1, 7, 14, 0x9bd343);
      lathe(x, y, 41, 46, 39, .95f, 16, 16, 0x7e3424);
      block3(x, y, 57, 77, 67, 5, gold);
      lathe(x, y, 62, 46, 40, 1, 9, 16, red);
      lathe(x, y, 71, 47, 39, .7f, 20, 16, 0xf59a31);
      lathe(x, y, 91, 33, 27, .4f, 9, 16, 0xffb641);
      for (int j = 0; j < 21; j++) {
        float a = rnd3() * TAU3, d = 7 + rnd3() * 23;
        lathe(x + cosf(a) * d, y + sinf(a) * d * .78f, 101 - d * .24f, 3, 1.6f, .61f, 2, 6, 0xffefaf);
      }
    } else if (i == 1 && (g.chapter == CANAL || g.chapter == LUNA || g.chapter == LAUNDRY)) {
      for (int j = 0; j < 6; j++) {
        float r = 48 * sqrtf(1 - j * j / 36.f);
        lathe(x, y, 14 + j * 10, r, .82f * r, sqrtf((36.f - (j + 1) * (j + 1)) / (36 - j * j)), 9.7f, 16,
              0x28bbcf);
        lathe(x, y, 12 + j * 10, r + 1, .82f * r + 1, 1, 3, 16, iron);
      }
      lathe(x, y, 71, 14, 14, .45f, 12, 10, gold);
      block3(x, y + 38, 14, 22, 6, 22, iron);
    } else if (i == 2 && g.chapter == CANAL) {
      for (int j = -1; j <= 1; j += 2)
        block3(x + 19 * j, y, 14, 9, 19, 52, iron);
      porthole3(x, y + 12, 74, 49, gold, 0x962473);
      for (int j = 0; j < 10; j++) {
        float a = j * TAU3 / 10;
        float xx = x + cosf(a) * 48, h = 74 + sinf(a) * 48;
        block3(xx, y + 17, h - 9, 15, 12, 13, j % 2 ? red : 0x1472ba);
        block3(xx, y + 17, h + 4, 16, 13, 3, gold);
      }
      porthole3(x, y + 19, 74, 11, gold, red);
    } else if (i == 0 && g.chapter == FREEZE) {
      block3(x, y, 14, 81, 49, 52, 0x5b9bb4);
      block3(x, y, 64, 72, 26, 3, iron);
      block3(x, y, 66, 55, 14, 33, 0xb36327);
      block3(x, y, 67, 47, 16, 28, 0xf0b054);
      porthole3(x + 23, y + 26, 36, 10, iron, red);
    } else if (i == 2 && g.chapter == FREEZE) {
      for (int j = 0; j < 6; j++) {
        float r = 47 * sqrtf(1 - j * j / 36.f);
        lathe(x, y, 14 + j * 9, r, r, .92f, 8, 12, pal.wall);
      }
      porthole3(x, y + 46, 26, 22, 0xa6d6ff, 0x102256);
    } else if (i == 3) {
      for (int j = -1; j <= 1; j++) {
        float xx = x + j * 28, yy = y + (j == 0 ? 15 : -9);
        int n = j == 1 ? 3 : j == 0 ? 2 : 5;
        for (int k = 0; k < n; k++) {
          lathe(xx, yy, 14 + 15 * k, 17, 17, 1, 13, 12, g.chapter == CANAL ? iron : pal.roof);
          lathe(xx, yy, 27 + 15 * k, 16, 16, 1, 2, 12, gold);
        }
        lathe(xx, yy, 14 + 15 * n, 10, 10, 1, 1, 12, iron);
        if (g.chapter == CANAL) {
          for (int k = 0; k < 6; k++)
            lathe(xx + rnd3() * 14 - 7, yy + rnd3() * 14 - 7, 16 + 15 * n, 5, 5, .2f, 6 + rnd3() * 9, 6,
                  k % 2 ? pal.bloom : pal.light);
        }
      }
    } else if (i == 2 && (g.chapter == LAUNDRY || g.chapter == FONDUE)) {
      lathe(x, y, 14, 38, 38, 1, 12, 14, iron);
      lathe(x, y, 26, 29, 29, 1, 61, 16, pal.roof);
      for (int j = 0; j < 7; j++)
        lathe(x, y, 29 + j * 8, 30, 30, 1, 2, 16, pal.wall);
      lathe(x, y, 87, 39, 39, .97f, 12, 14, gold);
      if (g.chapter == FONDUE)
        porthole3(x, y + 31, 54, 22, iron, 0xff6020);
    } else if (i == 0) {
      block3(x, y, 14, 77, 52, 45, pal.wall);
      for (int j = -3; j <= 3; j++) {
        unsigned stripe = j % 2 ? pal.roof : 0xffe7a1;
        block3(x + 12 * j, y, 59, 12, 70, 5, stripe);
        block3(x + 12 * j, y + 34, 49, 12, 4, 13, stripe);
      }
      block3(x, y + 27, 24, 62, 3, 24, iron);
      for (int j = -2; j <= 2; j++)
        lathe(x + 12 * j, y + 32, 22, 7, 7, .64f, 10, 7, j % 2 ? pal.bloom : gold);
      lathe(x, y, 64, 19, 19, .25f, 20, 8, pal.roof);
    } else if (i < 4) {
      spire3(x, y, 25 + i * 3, 42 + i * 8, pal.roof);
      if (g.chapter == COURT && i == 2)
        porthole3(x, y + 36, 60, 26, gold, 0xffd27e);
      if (i == 1)
        lathe(x - 31, y + 15, 14, 16, 16, .22f, 35, 10, pal.foam);
    } else if (g.chapter == LAUNDRY) {
      block3(x, y, 14, 145, 86, 123, 0xae6234);
      block3(x, y, 135, 153, 94, 9, gold);
      for (int k = -1; k <= 1; k += 2) {
        lathe(x + k * 69, y + 38, 13, 9, 9, 1, 146, 10, gold);
        lathe(x + k * 69, y + 38, 159, 15, 15, 0, 24, 10, pal.roof);
      }
      block3(x, y + 44, 16, 134, 5, 114, iron);
      for (int j = -1; j <= 1; j += 2) {
        block3(x + j * 61, y + 48, 20, 6, 6, 109, gold);
        block3(x + j * 50, y + 49, 118, 11, 4, 7, 0xffeba4);
      }
      porthole3(x, y + 51, 76, 59, 0xf19634, iron);
      porthole3(x, y + 55, 76, 50, gold, 0x36d8ff);
      for (int k = 0; k < 14; k++) {
        float a = k * TAU3 / 14;
        porthole3(x + 53 * cosf(a), y + 59, 76 + 53 * sinf(a), 2.9f, 0xffffca, iron);
      }
      for (int k = -1; k <= 1; k += 2) {
        lathe(x + k * 45, y - 18, 144, 12, 12, .93f, 39, 12, iron);
        for (int j = 0; j <= 2; j++)
          lathe(x + k * 45, y - 18, 147 + j * 15, 14, 14, 1, 4, 12, gold);
        lathe(x + k * 45, y - 18, 183, 11, 11, 1, 1, 12, 0x101431);
      }
      for (int j = -3; j <= 3; j++)
        block3(x + 6 * j, y, 144, 3, 33, 1, iron);
      for (int k = 0; k < 7; k++) {
        block3(x - 51 + k * 17, y + 45, 137, 12, 6, 5, k % 2 ? 0x983821 : gold);
      }
      lathe(x - 61, y + 69, 0, 25, 22, 1.1f, 27, 13, 0x924520);
      for (int k = 0; k < 3; k++)
        lathe(x - 61, y + 69, 4 + 10 * k, 28, 25, 1, 2, 13, gold);
      for (int k = 0; k < 20; k++)
        lathe(x - 61 + rnd3() * 32 - 16, y + 69 + rnd3() * 26 - 13, 27, 6, 6, .6f, 7 + rnd3() * 10, 7,
              0xcbffff);
      block3(x - 64, y + 96, 16, 16, 3, 16, red);
      block3(x - 69, y + 96, 9, 25, 4, 7, red);
      for (int j = 0; j < 9; j++)
        lathe(x - 37 + 9 * j, y + 61, 43 + 5 * cosf(j), 6, 5, .73f, 6 + j % 3, 8, 0xd8ffff);
    } else if (g.chapter == FONDUE) {
      lathe(x, y, 14, 60, 60, 1.34f, 70, 20, 0xb54918);
      lathe(x, y, 84, 86, 86, .95f, 10, 20, gold);
      lathe(x, y, 94, 74, 74, 1, 3, 20, 0xffcb13);
      for (int j = 0; j < 8; j++)
        lathe(x - 50 + rnd3() * 100, y - 40 + rnd3() * 80, 97, 9, 9, .38f, 7, 8, 0xffef77);
      block3(x + 37, y, 97, 9, 9, 99, 0x744134);
    } else if (g.chapter == FREEZE) {
      block3(x, y, 14, 92, 70, 162, red);
      block3(x, y + 36, 118, 92, 3, 5, iron);
      block3(x - 27, y + 41, 57, 7, 7, 45, 0xfefeee);
      for (int k = -1; k <= 1; k += 2) {
        lathe(x + k * 57, y, 14, 19, 19, .73f, 93, 10, 0xb3cbde);
        lathe(x + k * 57, y, 107, 17, 17, 0, 40, 10, red);
      }
    } else if (g.chapter == LUNA) {
      for (int k = 0; k < 9; k++) {
        float w = 80 * sqrtf(1 - k * k / 81.f);
        lathe(x, y, 14 + k * 11, w, w, sqrtf((81.f - (k + 1) * (k + 1)) / (81 - k * k)), 11, 24, gold);
      }
      porthole3(x, y + 81, 45, 34, iron, pal.foam);
      for (int j = 0; j < 5; j++)
        porthole3(x - 49 + 23 * j, y + 63, 79 + 6 * sinf(j * 4), 9, 0xf78a1a, 0x87320a);
    } else {
      block3(x, y, 14, 146, 74, 82, pal.wall);
      block3(x, y + 37, 14, 47, 5, 65, iron);
      for (int k = -1; k <= 1; k += 2) {
        if (g.chapter == CANAL) {
          lathe(x + k * 56, y, 14, 22, 22, .62f, 141, 12, iron);
          for (int j = 0; j < 3; j++)
            lathe(x + k * 56, y, 106 + j * 21, 18, 18, 1, 7, 12, red);
        } else
          spire3(x + 69 * k, y, 26, 100, pal.roof);
      }
      lathe(x, y, 96, 81, 56, .42f, 40, 8, pal.roof);
      porthole3(x, y + 42, 98, 17, gold, 0xff9434);
    }
  }
}
enum { ACROSS = 26, ROWS3 = 180 };
_Static_assert(ACROSS * ROWS3 * 6 <= CHUNK3, "the river must fit in one dynamic batch");
static void flow3(float time) {
  Pigment deep = RGB(pal.river), light = RGB(pal.foam);
  Pigment p[ACROSS + 1] = {0};
  Geo prev[ACROSS + 1] = {0};
  count3 = 0;
  for (int j = 0; j <= ROWS3; j++) {
    Geo west = {0}, nw = {0};
    Pigment pw = {0}, pn = {0};
    for (int i = 0; i <= ACROSS; i++) {
      float x = 810 + 10 * i, y = j * 7 - 70;
      // Bend the current with slow cross-stream eddies. Smaller glints travel
      // downstream at different rates without laying out a diamond grid.
      float u = x - 940 + 16 * sinf(.032f * y + .39f * time) + 8 * cosf(.049f * x + .021f * y - .6f * time);
      float along = y + 11 * cosf(.047f * u + .014f * y + .45f * time);
      float f = .76f * sinf(.042f * u + .072f * along - time) +
                .69f * cosf(along * .121f - u * .019f - time * 1.41f) +
                .54f * sinf(.237f * y + .012f * u - time * 1.97f) +
                .31f * cosf(.092f * u - .168f * along + time * .93f);
      float edge = fabsf(x - 940 - bank3(y));
      Geo v = pt3(x, y, -8 + f * 1.66f);
      float reflection = .085f * fminf(4, f * f) + fmaxf(0, (edge - 58) * .011f);
      for (int k = 0; k < 3; k++)
        if (fabsf(y - ((float[]){176, 515, 824})[k]) < 58)
          reflection *= .24f;
      Pigment c = tint3(deep, light, reflection);
      if (f > 1.83f)
        c = tint3(c, RGB(0xffffe8), .76f);
      if (j && i) {
        facet(west, nw, v, pw, pn, c);
        facet(nw, prev[i], v, pn, p[i], c);
      }
      nw = prev[i];
      pn = p[i];
      prev[i] = west = v;
      p[i] = pw = c;
    }
  }
  if (!stream)
    stream = submit3(true);
  else {
    t3_attribute *a = stream->attributes[T3_ATTR_POSITION], *b = stream->attributes[T3_ATTR_COLOR];
    memcpy(a->array, pos3, count3 * sizeof(Geo));
    memcpy(b->array, col3, count3 * sizeof(Pigment));
    a->version++;
    b->version++;
    count3 = 0;
  }
}
static void drawDistrict(void) {
  int w, h;
  cw_drawable_size(&w, &h);
  if (!stageRenderer) {
    stageRenderer = cw_render3d_window_renderer(w, h);
    lens = t3_orthographic_camera_new(-960, 960, 540, -540, 1, 8000);
  }
  if (districtId != g.chapter) {
    if (boardScene)
      t3_release(boardScene);
    boardScene = t3_scene_new();
    stream = NULL;
    districtId = g.chapter;
    rng3 = 343523u + districtId * 53;
    pal = districts[districtId];
    ground3();
    orchard3();
    pavement3();
    wild3();
    crossings3();
    borough3();
    if (count3)
      submit3(false);
  }
  flow3(clock_s() * (g.chapter == FONDUE ? .65f : 1.65f));
  float x = (960 - camX) / z, y = (540 - camY) / z, pitch = boardPitch();
  t3_object_set_scale(boardScene, 1, 1, 1 / pitch);
  y /= pitch;
  t3_object_set_position(lens, x, 4000 * pitch, y + 4000 * sqrtf(1 - pitch * pitch));
  t3_object_look_at(lens, x, 0, y);
  lens->left = -960 / z;
  lens->right = 960 / z;
  lens->top = 540 / z;
  lens->bottom = -540 / z;
  t3_camera_update_projection_matrix(lens);
  t3_renderer_reset_bindings(stageRenderer);
  t3_renderer_set_size(stageRenderer, w, h);
  cw_render3d_window_target(stageRenderer);
  t3_renderer_render(stageRenderer, boardScene, lens);
  const t3_render_info *stats = t3_renderer_info(stageRenderer);
  boardTriangles = stats->triangles;
  boardSkipped = stats->skipped;
}
static void finishDistrict(void *user) {
  (void)user;
  if (boardScene)
    t3_release(boardScene);
  if (lens)
    t3_release(lens);
  if (stageRenderer)
    t3_renderer_destroy(stageRenderer);
}
