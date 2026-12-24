// The board lives in XZ. Scale depth by the camera pitch so every world
// position on the playing plane stays registered to view() as the camera dips.
#include "cartwheel/platform.h"
#include "cartwheel/render3d.h"
#include "cartwheel/resource.h"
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
    {0x184d28, 0xaabe32, 0xe9b071, 0x00616a, 0x56ffe4, 0x16855b, 0xff6740, 0xb33c2c, 0xffdc94},
    {0x092e41, 0x45a068, 0x97869c, 0x064779, 0x58faff, 0x036c61, 0xfa78cf, 0x743ac1, 0xffbf62},
    {0xa24c28, 0xf4ae3b, 0xf7cc93, 0x252076, 0xa3a4ff, 0xca3721, 0xffae17, 0xa32440, 0xffe6ad},
    {0x5a8234, 0xe7c242, 0xcf7850, 0xe86610, 0xfff58c, 0x56761b, 0xff4e47, 0xd63523, 0xffce49},
    {0x508fcc, 0xf1ffff, 0x9fbcdb, 0x073183, 0x57faff, 0x106186, 0xff335b, 0xd8273e, 0xc3efff},
    {0x52347c, 0xb390d6, 0xf0b9c6, 0x18155f, 0x43eaff, 0x35cfde, 0xfe68bc, 0x7f47c6, 0xffbb36}};
static Palette pal;
enum { CHUNK3 = 48000 };
static Geo pos3[CHUNK3];
static Pigment col3[CHUNK3];
static int count3;
enum { TURF3, CAPITAL3, GROVE3, KEEP3, SHOP3, POLAR3, TRADE3, BANK3, WOOD3, WATER3, DRUM3, FINISH3 };
static int surface = -1;
static cw_res materials3[FINISH3];
static t3_vec2 uv3[CHUNK3];
static void fabrics3(void) {
  const char *names[FINISH3] = {"sod.png",   "capitals.png", "grove.png", "keeps.png",
                                "shops.png", "polar.png",    "trade.png", "banks.png",
                                "wood.png",  "ripples.png",  "drum.png"};
  for (int i = 0; i < FINISH3; i++) {
    cw_res_texture_set_srgb(names[i], true);
    materials3[i] = cw_res_load(names[i], CW_RES_TEXTURE);
  }
}
// Soft contact shadows on the static terrain. Store at half a grid cell,
// so baking cost is proportional to the footprint of each object.
static float shadeField[240][410];
static void shadow3(float x, float y, float size) {
  float u = (x + 75 + size * .22f) * .2f, v = (y + 60 - size * .22f) * .2f, r = size * .2f;
  for (int j = fmaxf(0, v - r); j < 240 && j < v + r; j++)
    for (int i = fmaxf(0, u - r * 1.6f); i < 410 && i < u + r * 1.6f; i++) {
      float a = (i - u) / r, b = (j - v) / r;
      float s = fmaxf(0, 1 - .52f * a * a - 2.95f * b * b);
      shadeField[j][i] = fmaxf(shadeField[j][i], s * s);
    }
}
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
  if (surface >= 0) {
    if (surface == TURF3) {
      for (int i = 0; i < count3; i++) {
        Geo p = pos3[i];
        float x = p.x, z = p.z;
        float u = x + .19f * z + 19 * sinf(z * .016f) + 9 * cosf(x * .025f);
        float v = z - .13f * x + 11 * cosf(x * .021f) + 14 * sinf(z * .013f);
        uv3[i] = (t3_vec2){u / 573.f, v / 382.f};
      }
    } else if (surface == WOOD3) {
      for (int i = 0; i < count3; i++) {
        Geo v = pos3[i];
        uv3[i] = (t3_vec2){(v.x - 810) / 275.f, (v.z + v.y * .4f) / 1060.f};
      }
    } else if (surface != WATER3)
      mat->alpha_test = .39f;
    t3_attribute *uv = t3_attribute_new(T3_FLOAT32, uv3, count3, 2);
    if (dynamic)
      uv->usage = T3_DYNAMIC_DRAW;
    t3_geometry_set_attribute(geo, T3_ATTR_UV, uv);
    t3_release(uv);
    t3_material_set_map(mat, cw_res_texture(materials3[surface]));
  }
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
static float shore3(float y, int side) {
  float d = 7 * sinf(.076f * y + side * 2.6f) + 3 * cosf(.153f * y + side) + 4 * sinf(.0321f * y);
  return 940 + bank3(y) + side * (92 + d);
}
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
  float shade = shadeField[(int)((y + 60) * .2f)][(int)((x + 75) * .2f)];
  return tint3(shade3(p, 1.4f + .47f * rnd3()), RGB(0x121631), .88f * shade);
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
        int sign = side ? 1 : -1;
        float bank = shore3(y, sign);
        float x = bank + sign * (i * 10 + (i ? rnd3() * 6 - 3 : 0));
        // Blend to an even grid outside the floodplain.
        x += (940 + sign * 92 - bank) * fminf(1, i / 7.f);
        Geo v = pt3(x, y, i == 0 ? -3.f : 0.f);
        Pigment p = earth3(x, y);
        if (i == 0)
          p = tint3(p, RGB(0x493e2a), .68f);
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
    unsigned beam = g.chapter == FREEZE ? 0x36568e : g.chapter == LUNA ? 0x422164 : 0x997678;
    block3(940, y, 0, 256, 89, 4, beam);
    float x = 814;
    while (x < 1066) {
      float w = fminf(1066 - x, 11 + rnd3() * 9);
      block3(x + w * .5f, y, 4, w - 1, 82 + rnd3() * 5, 2, rnd3() < .5f ? 0xffede1 : 0xd7c1b3);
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
// Group individual scenery meshes by material. Vertex depth follows the
// curvature of each crown or facade. The base stays on the ground when
// the camera changes pitch and the eaves project over the road.
static void surface3(int sheet) {
  if (count3)
    submit3(false);
  surface = sheet;
}
static void relief3(int cell, float x, float y, float width, float height, bool reverse, Pigment light) {
  if (count3 + 6 * 8 * 6 > CHUNK3)
    submit3(false);
  for (int row = 0; row < 6; row++)
    for (int column = 0; column < 8; column++) {
      static const int order[] = {0, 1, 3, 0, 3, 2};
      for (int k = 0; k < 6; k++) {
        float u = (column + (order[k] & 1)) / 8.f, v = (row + (order[k] >> 1)) / 6.f;
        float crown = 4 * u * (1 - u) * sinf(v * 3.14159265f);
        float depth = height * (.074f * crown - .43f * v);
        pos3[count3] = pt3(x + (u - .5f) * width, y + depth, 1 + height * (.88f * v + .11f * crown));
        col3[count3] = shade3(light, .68f + .4f * sqrtf(v) + .11f * crown);
        float tu = reverse ? 1 - u : u;
        float top = cell / 3 * 512 + 2, bottom = top + 508;
        if (surface == DRUM3) {
          uv3[count3++] = (t3_vec2){.002f + .996f * tu, .998f - .996f * v};
          continue;
        }
        if (surface == CAPITAL3 && cell == 4)
          top = 473;
        uv3[count3++] =
            (t3_vec2){(cell % 3 * 512 + 2 + tu * 508) / 1536.f, (bottom + (top - bottom) * v) / 1024.f};
      }
    }
}
static void embankments3(void) {
  surface3(BANK3);
  for (int side = -1; side <= 1; side += 2) {
    float y = -5;
    while (y < 1130) {
      y += 23 + rnd3() * 65;
      float x = shore3(y, side) + side * rnd3() * 8;
      if (road3(x, y) < 56)
        continue;
      float w = 25 + rnd3() * 50;
      int kind = g.chapter == FREEZE ? 3 : rnd3() < .46f ? 0 : 5;
      relief3(kind, x, y, w, w * (.54f + rnd3() * .44f), rnd3() < .5f, RGB(0xffffff));
      shadow3(x, y, w * .64f);
      if (g.chapter == FREEZE || g.chapter == LUNA)
        continue;
      if (rnd3() < .68f) {
        float b = 15 + rnd3() * 28;
        relief3(1, x + side * 14, y + 9, b, b * 1.17f, side == 1, RGB(0xe8ffbc));
      }
      if ((g.chapter == CANAL || g.chapter == LAUNDRY) && rnd3() < .52f) {
        for (int j = 0; j < 3; j++) {
          float s = 9 + rnd3() * 19;
          relief3(4, x - side * (21 + rnd3() * 22), y + rnd3() * 35 - 17, s, s * .58f, j == 1, RGB(0xd5fff4));
        }
      }
    }
  }
  for (int j = 0; j < 72; j++) {
    float x = rnd3() * 1920, y = rnd3() * 1090;
    if (fabsf(x - 940) < 150 || road3(x, y) < 65)
      continue;
    float size = 19 + rnd3() * 43;
    int kind = g.chapter == FREEZE ? 3 : g.chapter == LUNA ? 0 : (j % 9 == 0 ? 2 : j % 3 ? 1 : 5);
    relief3(kind, x, y, size, size * (.48f + rnd3() * .58f), rnd3() < .5f, RGB(0xe8e6ff));
    shadow3(x, y, size * .6f);
  }
}
// A low shelf of wet shingle gives the water a broken edge under the sedges.
static void shingle3(void) {
  for (int side = -1; side <= 1; side += 2) {
    for (int n = 0; n < 460; n++) {
      float y = 1080 * rnd3(), r = 1 + 5 * rnd3();
      float x = shore3(y, side) + side * (rnd3() * 17 - 8);
      unsigned color = g.chapter == FREEZE ? 0x91bed7 : (n % 3 ? 0x816754 : 0x536271);
      lathe(x, y, -11, r * 1.46f, r, .58f, 6 + rnd3() * 7, 5 + n % 3, color);
    }
  }
}
static void woodlands3(void) {
  surface3(GROVE3);
  // Leave long, unbroken sightlines down all three approach roads. Large
  // silhouettes frame the board, smaller undergrowth follows the water.
  for (int j = 0; j < 535; j++) {
    float x = rnd3() * 1940, y = rnd3() * 1170;
    if (fabsf(x - 940) < 138)
      continue;
    float edge = fminf(fminf(x, 1920 - x), fminf(y - 84, 1110 - y));
    bool border = edge < 77;
    if (!border && rnd3() < .83f)
      continue;
    bool tall = border && rnd3() < .65f;
    float w = tall ? 80 + rnd3() * 127 : 14 + rnd3() * (border ? 69 : 37);
    if (edge > 35 && road3(x, y) < 41 + w * .17f)
      continue;
    bool clear = true;
    for (int n = 0; n < 6; n++)
      if (hypotf(x - sites[n].x, y - sites[n].y) < 90 + .54f * w)
        clear = false;
    if (!clear)
      continue;
    int kind = tall ? (rnd3() < (g.chapter == COURT ? .77f : .29f) ? 1 : 0) : (rnd3() < .5f ? 3 : 4);
    if (g.chapter == FREEZE)
      kind = 2;
    if (g.chapter == LUNA)
      kind = 5;
    float h = w * (.63f + .55f * rnd3());
    float warm = rnd3();
    Pigment tone = {.48f + .61f * warm, .55f + rnd3() * .52f, 1.14f - .73f * warm};
    if (g.chapter == LAUNDRY)
      tone.r *= .71f;
    if (g.chapter == FREEZE)
      tone.b *= 1.46f;
    relief3(kind, x, y, w, h, rnd3() < .5f, tone);
    shadow3(x, y, w * .68f);
  }
}
static void borough3(void) {
  // Four outposts, the keep and the chapter's siege target.
  static const int stations[CHAPTERS][4] = {{3, 2, 1, 4},     {6, 18, 7, 5},    {8, 19, 9, 5},
                                            {20, 21, 10, 11}, {12, 22, 13, 14}, {15, 17, 16, 23}};
  for (int i = 0; i < 6; i++) {
    int id = i == MILL ? g.chapter : i == KEEP ? 0 : stations[g.chapter][i];
    float x = sites[i].x + (i == MILL ? 55 : i == KEEP ? -84 : (i < 2 ? -76 : 72));
    float y = sites[i].y + (i == MILL ? 62 : i == KEEP ? 51 : i % 2 ? 77 : 37);
    float size = i == MILL ? 264 : i == KEEP ? 219 : i % 2 ? 158 : 143;
    bool laundry = i == MILL && g.chapter == LAUNDRY;
    if (laundry)
      x -= 15;
    surface3(laundry ? DRUM3 : i == MILL ? CAPITAL3 : KEEP3 + id / 6);
    shadow3(x, y, size * .56f);
    relief3(id % 6, x, y, size, size, false, RGB(0xffffff));
  }
  surface3(-1);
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
      float edge = 92 - fabsf(x - shore3(y, x > 940 ? 1 : -1));
      Geo v = pt3(x, y, -8 + f * 1.66f);
      float reflection = .065f * fminf(4, f * f) + fmaxf(0, (edge - 51) * .012f);
      for (int k = 0; k < 3; k++)
        if (fabsf(y - ((float[]){176, 515, 824})[k]) < 58)
          reflection *= .24f;
      Pigment c = shade3(tint3(deep, light, reflection), 1.86f);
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
  for (int i = 0; i < count3; i++) {
    Geo p = pos3[i];
    uv3[i] = (t3_vec2){(p.x + .11f * p.z + p.y * 1.43f - 696) / 548.f,
                       (p.z - 179 - p.y * 1.15f + 6 * sinf(time + p.x * .027f)) / 650.f};
  }
  if (!stream) {
    surface = WATER3;
    stream = submit3(true);
    surface = -1;
  } else {
    t3_attribute *a = stream->attributes[T3_ATTR_POSITION], *b = stream->attributes[T3_ATTR_COLOR];
    t3_attribute *uv = stream->attributes[T3_ATTR_UV];
    memcpy(uv->array, uv3, count3 * sizeof(t3_vec2));
    uv->version++;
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
    fabrics3();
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
    memset(shadeField, 0, sizeof shadeField);
    embankments3();
    woodlands3();
    borough3();
    surface3(TURF3);
    ground3();
    surface3(-1);
    shingle3();
    pavement3();
    wild3();
    surface3(WOOD3);
    crossings3();
    surface3(-1);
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
  if (stageRenderer)
    for (int i = 0; i < FINISH3; i++)
      cw_res_release(materials3[i]);
  if (lens)
    t3_release(lens);
  if (stageRenderer)
    t3_renderer_destroy(stageRenderer);
}
