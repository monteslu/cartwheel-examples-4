// Armour is built from elliptical courses and folded plates in model space.
// Local +Z faces the viewer. All four figures share one dynamic PBR mesh.
#include "champions.h"
#include "arena.h"
#include "cartwheel/debug.h"
#include "cartwheel/surface.h"
#include "three.h"
#include <math.h>
#include <stdlib.h>
#define TAU 6.283185307f
#define V(x, y, z) ((P){x, y, z})
typedef t3_vec3 P;
enum { CAP = 98000 };
static t3_geometry *geo;
static float *xyz, *rgb, *normal;
static int used, overflow;
static P origin;
static float cr, sr;
static float size, cs, sn, up, front, phase;
static const P gold = {.99, .49, .085}, cream = {1, .86, .42}, iron = {.046, .072, .13}, voids = {.003, .006, .016};
static const P house[] = {{.82, .028, .036}, {.025, .24, .88}, {.008, .44, .22}, {1, .32, .018}};
static const P edge[] = {{1, .35, .035}, {.42, .89, 1}, {.54, 1, .26}, {1, .82, .17}};
static P add(P a, P b) { return V(a.x + b.x, a.y + b.y, a.z + b.z); }
static P scale(P a, float f) { return V(a.x * f, a.y * f, a.z * f); }
static P cross(P a, P b) { return V(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static P unit(P a) { return scale(a, 1 / sqrtf(fmaxf(.00000001f, a.x * a.x + a.y * a.y + a.z * a.z))); }
static P world(P p) {
  float x = cs * p.x + sn * p.z, z = cs * p.z - sn * p.x;
  float y = x * sr + p.y * cr;
  return add(origin, scale(V(x * cr - p.y * sr, up * y + front * z, -front * y + up * z), size));
}
static void tri(P a, P b, P c, P color) {
  if (used + 3 > CAP) {
    overflow++;
    return;
  }
  P v[] = {world(a), world(b), world(c)};
  P n = unit(cross(add(v[1], scale(v[0], -1)), add(v[2], scale(v[0], -1))));
  for (int k = 0; k < 3; k++) {
    int m = 3 * used++;
    xyz[m] = v[k].x;
    xyz[m + 1] = v[k].y;
    xyz[m + 2] = v[k].z;
    normal[m] = n.x;
    normal[m + 1] = n.y;
    normal[m + 2] = n.z;
    rgb[m] = color.x;
    rgb[m + 1] = color.y;
    rgb[m + 2] = color.z;
  }
}
static void face(P a, P b, P c, P d, P color) {
  tri(a, b, c, color);
  tri(a, c, d, color);
}
static P rim(P p, float r, float depth, float angle) { return add(p, V(r * sinf(angle), 0, r * depth * cosf(angle))); }
static void curved_normal(int start, P a, P b) {
  if (start + 6 > CAP)
    return;
  a = unit(add(world(a), scale(origin, -1)));
  b = unit(add(world(b), scale(origin, -1)));
  for (int i = 0; i < 6; i++) {
    P d = i == 0 || i == 3 || i == 5 ? a : b;
    int m = 3 * (start + i);
    normal[m] = d.x;
    normal[m + 1] = d.y;
    normal[m + 2] = d.z;
  }
}
static void course(P p, float r, float r2, float h, float depth, int sides, P color) {
  if (size > 1.1f)
    sides *= 4;
  P top = add(p, V(0, h, 0));
  for (int k = 0; k < sides; k++) {
    float a = TAU * k / sides, b = TAU * (k + 1) / sides;
    P u = rim(top, r2, depth, a), v = rim(top, r2, depth, b);
    int start = used;
    face(rim(p, r, depth, a), rim(p, r, depth, b), v, u, color);
    float slope = (r - r2) / h;
    curved_normal(start, V(sinf(a), slope, cosf(a) / depth), V(sinf(b), slope, cosf(b) / depth));
    if (r2 > 0)
      tri(u, v, top, color);
  }
}
// Elliptical shell with continuous normals across the rings of latitude.
static void dome(P p, float r, float h, float depth, P color) {
  int slices = size > 1 ? 44 : 12, rows = size > 1 ? 10 : 4;
  for (int k = 0; k < slices; k++) {
    float a = TAU * k / slices, b = TAU * (k + 1) / slices;
    P u = V(sinf(a), 0, cosf(a)), v = V(sinf(b), 0, cosf(b));
    P lo[2] = {rim(p, r, depth, a), rim(p, r, depth, b)};
    P n[2] = {V(u.x, 0, u.z / depth), V(v.x, 0, v.z / depth)};
    for (int j = 1; j <= rows; j++) {
      float angle = TAU * j / (4 * rows), c = cosf(angle), y = sinf(angle);
      P q = add(p, V(0, h * y, 0)), hi[] = {rim(q, r * c, depth, a), rim(q, r * c, depth, b)};
      P m[] = {V(c * u.x, r * y / h, c * u.z / depth), V(c * v.x, r * y / h, c * v.z / depth)};
      int start = used;
      face(lo[0], lo[1], hi[1], hi[0], color);
      if (start + 6 > CAP)
        return;
      P normals[] = {n[0], n[1], m[1], n[0], m[1], m[0]};
      for (int l = 0; l < 6; l++) {
        P d = unit(add(world(normals[l]), scale(origin, -1)));
        int ix = 3 * (start + l);
        normal[ix] = d.x;
        normal[ix + 1] = d.y;
        normal[ix + 2] = d.z;
      }
      for (int l = 0; l < 2; l++) {
        lo[l] = hi[l];
        n[l] = m[l];
      }
    }
  }
}
// A raised ridge between two tips, for feathers, horns, visor slits and jewels.
static void blade(P a, P b, float width, float height, P color) {
  P mid = scale(add(a, b), .5f), d = unit(V(a.y - b.y, b.x - a.x, 0));
  P left = add(mid, scale(d, width)), right = add(mid, scale(d, -width)), peak = add(mid, V(0, 0, height));
  tri(a, right, peak, color);
  tri(right, b, peak, scale(color, .78f));
  tri(b, left, peak, color);
  tri(left, a, peak, scale(color, 1.24f));
}
static void jewel(float x, float y, float z, float w, P color) {
  blade(V(x, y - w * 1.4f, z), V(x, y + w * 1.4f, z), w, .36f * w, gold);
  blade(V(x, y - w, z + .37f * w), V(x, y + w, z + .37f * w), w * .69f, .54f * w, color);
}
static void crest(int i, int side, P trim) {
  float s = side;
  if (i == 0) {
    // Curved horn, tapered along its entire length with a brass socket.
    int segments = size > 1 ? 23 : 8, around = size > 1 ? 14 : 7;
    P ring[24];
    for (int j = 0; j <= segments; j++) {
      float t = (float)j / segments, a = t * 1.48f, w = 16 * powf(1 - t, .84f);
      P center = V(s * (43 + 42 * sinf(a)), 18 + 66 * (1 - cosf(a)), 9 * sinf(a));
      P crossAxis = unit(V(-s * 66 * sinf(a), 42 * cosf(a), 0));
      P prev = {0}, old = {0};
      for (int k = 0; k <= around; k++) {
        float b = TAU * k / around;
        P dir = add(scale(crossAxis, cosf(b)), V(0, 0, sinf(b)));
        P pt = add(center, scale(dir, w));
        if (k && j) {
          int first = used;
          face(old, ring[k], pt, prev, j * 4 < segments ? gold : cream);
          float c = b - TAU / around;
          P last = add(scale(crossAxis, cosf(c)), V(0, 0, sinf(c)));
          curved_normal(first, scale(last, s), scale(dir, s));
        }
        if (j)
          old = ring[k];
        ring[k] = prev = pt;
      }
    }
  } else if (i == 1) {
    for (int k = 0; k < 4; k++) {
      float y = 4 + k * 10;
      blade(V(s * 43, y - 18, 8), V(s * (96 - 5 * k), y + 26 + 10 * k, -8), 10, 9, k == 3 ? cream : trim);
    }
  } else if (i == 2) {
    blade(V(s * 37, 14, 0), V(s * 78, 87, -4), 11, 9, gold);
    blade(V(s * 57, 47, 1), V(s * 47, 95, 2), 6, 6, cream);
    blade(V(s * 49, 31, 4), V(s * 97, 53, -2), 7, 6, trim);
    blade(V(s * 57, 55, 4), V(s * 88, 73, 0), 5, 5, trim);
  } else {
    for (int k = 0; k < 5; k++) {
      float a = .14f + k * .37f;
      blade(V(s * 41 * cosf(a), 15 + 41 * sinf(a), -14), V(s * 95 * cosf(a), 15 + 89 * sinf(a), -18), 12, 10,
            k % 2 ? gold : cream);
    }
  }
}
static void champion(int i, float yaw, float nod) {
  P c = house[i], trim = edge[i];
  cs = cosf(yaw * .55f);
  sn = sinf(yaw * .55f);
  // Layered gorget, cloak and shoulder plates.
  course(V(0, -98, 0), 44, 69, 37, .62f, 12, scale(c, .46f));
  course(V(0, -62, 0), 69, 46, 21, .62f, 12, c);
  for (int j = -1; j <= 1; j += 2) {
    P p = V(61 * j, -78, 0);
    course(p, 30, 37, 14, 1, 10, iron);
    course(add(p, V(0, 14, 0)), 38, 38, 5, 1, 10, gold);
    dome(add(p, V(0, 19, 0)), 38, 29, 1, c);
    // Raised rim follows the shoulder, with a stone set in the clasp.
    for (int k = 0; k < 12; k++) {
      float a = k * .13f, b = a + .13f;
      P q = V(j * 61, -59 + 29 * sinf(a), 39 * cosf(a));
      P t = V(j * 61, -59 + 29 * sinf(b), 39 * cosf(b));
      face(add(q, V(-2, 0, 0)), add(q, V(2, 0, 0)), add(t, V(2, 0, 0)), add(t, V(-2, 0, 0)), gold);
    }
    jewel(61 * j, -60, 40, 7, scale(trim, 2.4f));
    blade(V(0, -84, 44), V(j * 52, -51, 42), 6, 6, gold);
    blade(V(0, -93, 39), V(j * 39, -70, 40), 3, 4, trim);
  }
  jewel(0, -76, 49, 13, scale(trim, 2.1f));
  origin = add(origin, scale(V(0, up * nod, -front * nod), size));
  cs = cosf(yaw);
  sn = sinf(yaw);
  course(V(0, -56, 0), 35, 53, 22, .91f, 16, iron);
  course(V(0, -34, 0), 53, 55, 8, .91f, 16, gold);
  course(V(0, -26, 0), 55, 56, 39, .91f, 16, voids);
  dome(V(0, 12, 0), 60, 48, .91f, c);
  course(V(0, 11, 0), 60, 60, 2, .91f, 16, gold);
  for (int s = -1; s <= 1; s += 2) {
    crest(i, s, trim);
    blade(V(s * 47, -15, 28), V(s * 65, 17, 21), 14, 11, gold);
    // Mask, glowing eyes and cheek guards.
    float chin = i == 1 ? -60 : i == 2 ? -42 : -52;
    face(V(0, chin, 57), V(s * 44, -32, 39), V(s * 54, 5, 30), V(0, -19, 60), i == 3 ? iron : scale(c, .62f));
    tri(V(0, -19, 60), V(s * 54, 5, 30), V(s * 38, -10, 46), trim);
    blade(V(s * 9, -10, 56), V(s * 40, i == 2 ? -5 : 1, 41), i == 3 ? 7 : 4.5f, 4, scale(trim, 3.7f));
    if (i == 0 || i == 3) {
      for (int j = 0; j < 3; j++) {
        float x = 10 + j * 7, z = 60 - j * 2.6f;
        blade(V(s * x, -41 + j * 3, z), V(s * (x + 1), -22 + j * 2, z + 2), 2, 1, i ? gold : voids);
      }
    } else {
      blade(V(0, chin + 3, 60), V(s * 45, -20, 44), 4, 3, i == 1 ? cream : trim);
      blade(V(0, chin + 14, 61), V(s * 45, -14, 43), 3, 3, iron);
    }
    // Three bands wrap from the nose bridge to the hinge of the visor.
    for (int k = 0; k < 16; k++) {
      float a = .08f * k, b = .08f * (k + 1);
      P q = V(s * 63 * sinf(a), 1 + 12 * sinf(a), 63 * cosf(a));
      P t = V(s * 63 * sinf(b), 1 + 12 * sinf(b), 63 * cosf(b));
      P lift = V(0, 10, 0), r = V(s * 3 * sinf(a), 2, 3 * cosf(a)), v = V(s * 3 * sinf(b), 2, 3 * cosf(b));
      face(q, t, add(t, v), add(q, r), scale(gold, .53f));
      face(add(q, r), add(t, v), add(t, lift), add(q, lift), gold);
      face(add(q, lift), add(t, lift), add(t, V(0, 13, 0)), add(q, V(0, 13, 0)), cream);
    }
    blade(V(0, 13, 66), V(s * 30, 52, 38), 5, 6, trim);
  }
  blade(V(0, i == 1 ? -62 : -52, 59), V(0, 14, 64), i == 1 ? 14 : 7, i == 1 ? 24 : 10, gold);
  blade(V(0, 0, 68), V(0, 67, 32), 12, 15, gold);
  jewel(0, 19, 76, 10, scale(trim, 2.35f));
}
void champions_init(cw_node root) {
  geo = t3_geometry_new();
  float *zero = calloc(CAP * 3, sizeof(float));
  int attrs[] = {T3_ATTR_POSITION, T3_ATTR_NORMAL, T3_ATTR_COLOR};
  for (int i = 0; i < 3; i++)
    t3_geometry_set_attribute(geo, attrs[i], t3_attribute_new(T3_FLOAT32, zero, CAP, 3));
  free(zero);
  xyz = t3_attribute_f32(geo->attributes[T3_ATTR_POSITION]);
  normal = t3_attribute_f32(geo->attributes[T3_ATTR_NORMAL]);
  rgb = t3_attribute_f32(geo->attributes[T3_ATTR_COLOR]);
  t3_material *mat = t3_mesh_physical_material_new(0xffffff);
  mat->side = T3_DOUBLE_SIDE;
  mat->vertex_colors = true;
  mat->roughness = .235f;
  mat->clearcoat = 1;
  mat->clearcoat_roughness = .135f;
  mat->metalness = .58f;
  static const cw_surface_param studio[] = {{"studio", CW_SURFACE_VEC4, .value = {-.44f, .8f, .3f, 1}}};
  cw_surface_register(&(cw_surface_desc){.name = "enamel", .params = studio, .param_count = 1});
  cw_surface_apply(mat, "enamel");
  t3_mesh *mesh = t3_mesh_new(geo, mat);
  mesh->base.frustum_culled = false;
  mesh->base.receive_shadow = true;
  cw_node n = cw_node_new("Node3D", "Champions");
  cw_node_add_child(root, n);
  t3_object_add(cw_node3d_object(n), mesh);
  t3_release(mesh);
  t3_release(mat);
  t3_release(geo);
  cw_debug_i32("arena.champion_vertices", &used);
  cw_debug_i32("arena.champion_overflow", &overflow);
}
static float cameraUp, cameraFront;
static void portrait(float x, float y, float zoom, float depth) {
  float f = (5380 - depth) / 5137.76f;
  origin = V(910 + (x - 960) * f, cameraUp * depth + (540 - y) * cameraFront * f,
             440 + cameraFront * depth - (540 - y) * cameraUp * f);
  size = zoom * f;
}
// Props share the armour material. Roll in screen space keeps fins and labels
// legible even on the near rail of the perspective camera.
static void bar(float x, float y, float z, float w, float h, float d, P c) {
  float l = x - w / 2, r = x + w / 2, t = y + h / 2, b = y - h / 2;
  P a = V(l, b, z), e = V(r, b, z), f = V(r, t, z), g = V(l, t, z), v = V(0, 0, -d);
  face(a, e, f, g, c);
  face(g, f, add(f, v), add(g, v), scale(c, 1.6f));
  face(a, e, add(e, v), add(a, v), iron);
  face(a, g, add(g, v), add(a, v), scale(c, .64f));
  face(e, f, add(f, v), add(e, v), scale(c, .64f));
}
static void flame(float x, float y, float z, float h, float seed) {
  float w = fabsf(h) * .29f, t = phase * 6 + seed;
  P base = V(x, y, z), tip = V(x + w * sinf(t), y + h * (1 + .18f * cosf(t * 1.83f)), z);
  blade(base, tip, w, 3, V(3, .12, .004));
  blade(add(base, V(0, 0, 4)), add(scale(add(base, tip), .5f), V(0, 0, 4)), w * .57f, 2, V(5, 2, .12));
}
static void prop(int kind, float roll, float spin) {
  cr = cosf(roll);
  sr = sinf(roll);
  cs = cosf(spin);
  sn = sinf(spin);
  P red = V(1, .027, .013), white = V(.93, .99, 1);
  if (kind == SHOT || kind == BOLT) {
    course(V(0, -20, 0), 10, 7, 6, 1, 8, iron);
    course(V(0, -16, 0), 8, 11, 11, 1, 8, gold);
    course(V(0, -5, 0), 11, 11, 17, 1, 8, white);
    course(V(0, 12, 0), 11, 0, 19, 1, 8, red);
    for (int s = -1; s <= 1; s += 2) {
      face(V(7 * s, -14, 0), V(20 * s, -23, 0), V(18 * s, -8, 0), V(8 * s, 3, 0), red);
      tri(V(7 * s, -14, 0), V(18 * s, -8, 0), V(8 * s, 3, 0), gold);
    }
    course(V(0, 1, 10), 5, 5, 6, .6f, 8, iron);
    bar(0, 5, 14, 5, 3, 1, V(.15, 2, 3));
    if (kind == SHOT)
      flame(0, -17, 0, -45, 0);
  } else if (kind == FIRE || kind == MOLOTOV) {
    P glass = V(.012, .40, .13);
    course(V(0, -25, 0), 11, 14, 4, 1, 8, glass);
    course(V(0, -21, 0), 14, 14, 30, 1, 8, glass);
    course(V(0, 9, 0), 14, 6, 9, 1, 8, glass);
    course(V(0, 18, 0), 6, 6, 12, 1, 8, glass);
    course(V(0, 27, 0), 8, 8, 4, 1, 8, gold);
    course(V(0, -15, 0), 14.5f, 14.5f, 15, 1, 8, cream);
    blade(V(0, -15, 15), V(0, 1, 15), 6, 2, red);
    bar(-7, 5, 13, 2, 10, 1, white);
    blade(V(0, 28, 0), V(9, 39, 0), 4, 3, cream);
    flame(8, 35, 0, kind == FIRE ? 18 : 30, 2);
  } else if (kind == WIDE || kind == SMALL) {
    P c = kind == WIDE ? V(.012, 1.8, .34) : V(2, .012, .19);
    bar(0, 0, 5, 50, 15, 11, c);
    if (kind == WIDE)
      bar(0, 0, 6, 15, 50, 11, c);
  } else if (kind == RAINBOW) {
    P hue[] = {V(1, .02, .05), V(1, .38, .01), V(1, .94, .03),  V(.02, .95, .17),
               V(.02, .62, 1), V(.19, .08, 1), V(.92, .02, .77)};
    for (int j = 0; j < 7; j++) {
      float a = TAU * j / 7, b = TAU * (j + 1) / 7;
      course(V(0, 7 * j - 24, 0), 24 * sinf(a * .5f), 24 * sinf(b * .5f), 7, 1, 10, hue[j]);
    }
  } else if (kind == MEND) {
    P c = V(.04, .82, 1.7);
    bar(0, -11, 6, 37, 20, 12, c);
    bar(0, 5, 9, 47, 9, 16, c);
    for (int j = -1; j <= 1; j++)
      bar(17 * j, 15, 9, 12, 13, 16, c);
    bar(0, -14, 7, 12, 15, 1, iron);
  } else {
    for (int s = -1; s <= 1; s += 2) {
      blade(V(s * 5, -8, 1), V(s * 23, 29, 0), 8, 5, V(1.3, .27, 3));
      blade(V(s * 12, -11, 3), V(-s * 3, -3, 3), 4, 3, gold);
      blade(V(s * 3, -7, 0), V(-s * 6, -24, 0), 4, 3, cream);
    }
  }
}
static void props(const Match *g, bool title, int art) {
  up = cameraUp;
  front = cameraFront;
  if (title) {
    if (art == 1 || art == 0) {
      if (!art) {
        portrait(960, 105, 1.24f, 1450);
        prop(RAINBOW, -.38f, .51f * phase);
      }
      float y = art ? 855 : 105;
      portrait(art ? 712 : 883, y, art ? 2.45f : 1.45f, 1500);
      prop(BOLT, .55f, 0);
      portrait(art ? 1208 : 1037, y, art ? 1.93f : 1.21f, 1500);
      prop(FIRE, -.46f, .15f);
    }
    return;
  }
  for (int i = 0; i < 4; i++) {
    const Lord *l = g->l + i;
    if (!l->alive)
      continue;
    for (int j = 0; j < WALL; j++) {
      const Stone *b = l->wall + j;
      if (!b->hp || (b->rune != BOLT && b->rune != FIRE))
        continue;
      Pt stone = screen_at(b->p, wall_top(j) + 4);
      portrait(stone.x, stone.y, b->rune == FIRE ? .322f : .405f, 330);
      prop(b->rune, b->rune == FIRE ? .65f : -.65f, 0);
    }
    Shield q = l->shield;
    for (int k = 0; k < l->ammo; k++) {
      float d = (k ? 1 : -1) * q.length * .28f;
      Pt p = screen_at((Pt){q.p.x + d * q.n.y, q.p.y - d * q.n.x}, 44);
      portrait(p.x, p.y, .68f, 550);
      prop(BOLT, atan2f(-q.n.x, -q.n.y), 0);
    }
  }
  if (g->state == SERVE && g->round == 1) {
    int order[] = {WIDE, MEND, BOLT, SMITE, FIRE, RAINBOW, SMALL};
    for (int j = 0; j < 7; j++) {
      portrait(672 + j * 78 + (j == 6 ? 98 : 0), 749, j == 4 ? .82f : 1, 820);
      prop(order[j], j == 2 ? -.37f : j == 4 ? .37f : 0, .31f * sinf(phase + j));
    }
  }
  for (int k = 0; k < ITEMS; k++) {
    const Orb *a = g->items + k;
    if (!a->kind)
      continue;
    Pt p = prop_point(a);
    float roll = .12f * sinf(phase * 3 + k), spin = .42f * sinf(phase * 2 + k);
    if (a->kind == SHOT) {
      roll = atan2f(-a->v.x, -a->v.y * .866f);
      spin = 0;
    }
    if (a->kind == MOLOTOV)
      roll = a->age * .135f;
    if (a->kind == BOLT)
      roll -= .46f;
    if (a->kind == FIRE)
      roll += .46f;
    portrait(p.x, p.y, a->kind == FIRE ? .81f : 1.04f, 750);
    prop(a->kind, roll, spin);
  }
}
void champions_frame(const Match *g, int tick, bool title, int art, float tilt) {
  cameraUp = cosf(tilt);
  cameraFront = sinf(tilt);
  cr = 1;
  sr = 0;
  used = overflow = 0;
  phase = tick * .023f;
  float reflection[] = {-.4f + .44f * sinf(phase * .78f), .81f, .46f + .18f * cosf(phase * .71f), 1};
  cw_surface_set_global("enamel", "studio", reflection, 4);
  up = sinf(tilt + .13f);
  front = cosf(tilt + .13f);
  for (int i = 0; i < 4; i++) {
    int side = i == 0 || i == 3 ? 1 : -1;
    float yaw = side * .42f + .1f * sinf(phase + i);
    if (!title) {
      if (!g->l[i].alive)
        continue;
      Pt p = corner(i, KX, KY);
      origin = V(p.x, 73, p.y);
      size = .44f;
      yaw = .49f * (g->ball.x - p.x) / W;
    } else if (art == 2) {
      if (i)
        continue;
      portrait(960, 527, 4.54f, 1100);
    } else if (art == 1) {
      const float x[] = {829, 1091, 1111, 809}, y[] = {613, 613, 351, 351};
      portrait(x[i], y[i], 1.43f, i < 2 ? 1100 : 750);
    } else
      portrait(300 + (side < 0 ? 1320 : 0), i < 2 ? 273 : 781, 2.13f, 1100);
    champion(i, yaw, 2.8f * sinf(phase * 1.6f + i));
  }
  props(g, title, art);
  geo->draw_count = used;
  geo->attributes[T3_ATTR_POSITION]->version++;
  geo->attributes[T3_ATTR_COLOR]->version++;
  geo->attributes[T3_ATTR_NORMAL]->version++;
}
