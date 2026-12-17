// Coordinates are shared with match.c. The playing plane is XZ and Y is height.
// Four indexed batches keep draw count independent of the number of surviving stones.
#include "arena.h"
#include "cartwheel/render3d.h"
#include "cartwheel/resource.h"
#include "cartwheel/pipeline.h"
#include "cartwheel/scene_file.h"
#include "cartwheel/debug.h"
#include "three.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#define TAU 6.283185307f
#define DIST 5380.f
#define FOCAL 5137.76f
static cw_node camera;
static float pitch_cos = .8660254f, pitch_sin = .5f;
static void place_camera(float intro) {
  float tilt = TAU / 12 + intro * .32f;
  pitch_cos = cosf(tilt);
  pitch_sin = sinf(tilt);
  cw_node3d_set_position(camera, (t3_vec3){W * .5f, DIST * pitch_cos, H * .5f + DIST * pitch_sin});
  cw_node3d_look_at(camera, (t3_vec3){W * .5f, 0, H * .5f}, (t3_vec3){0, 1, 0});
}
typedef t3_vec3 P;
#define V(x, y, z) ((P){x, y, z})
static const P brass = {.88, .43, .09}, light = {1, .83, .42}, dark = {.028, .023, .037};
static const P tint[] = {{.86, .012, .018}, {.016, .17, .93}, {.009, .48, .179}, {1, .39, .011}};
static P mul(P c, float f) { return V(c.x * f, c.y * f, c.z * f); }
static P plus(P a, P b) { return V(a.x + b.x, a.y + b.y, a.z + b.z); }
static P lerp(P a, P b, float t) { return plus(mul(a, 1 - t), mul(b, t)); }
Pt screen_at(Pt p, float h) {
  float z = p.y - H * .5f, s = FOCAL / (DIST - pitch_sin * z - pitch_cos * h);
  return (Pt){960 + (p.x - W * .5f) * s, 540 + (pitch_cos * z - pitch_sin * h) * s};
}
enum { NX = 220, NZ = 160, STEP = 10, MAXQ = 16000 };
static t3_geometry *court, *solid;
typedef struct {
  t3_geometry *geo;
  float *xyz, *rgb, *uv;
  int count;
} Finish;
static Finish stonework, enamel;
static float *pos, *col, *floor_color;
static int count, triangles, overflow;
static const Match *game;
static int time_now;
static t3_geometry *batch(cw_node root, const char *name, int nv, int nq, bool floor, const char *map) {
  t3_geometry *geo = t3_geometry_new();
  float *zero = calloc(nv * 3, sizeof(float));
  t3_geometry_set_attribute(geo, T3_ATTR_POSITION, t3_attribute_new(T3_FLOAT32, zero, nv, 3));
  t3_geometry_set_attribute(geo, T3_ATTR_COLOR, t3_attribute_new(T3_FLOAT32, zero, nv, 3));
  if (map)
    t3_geometry_set_attribute(geo, T3_ATTR_UV, t3_attribute_new(T3_FLOAT32, zero, nv, 2));
  free(zero);
  uint16_t *idx = malloc(nq * 6 * sizeof *idx);
  for (int k = 0; k < nq; k++) {
    int a = floor ? k + k / NX : k * 4, b = a + 1, c = floor ? a + NX + 2 : a + 2, d = floor ? c - 1 : a + 3;
    uint16_t q[] = {a, b, c, a, c, d};
    memcpy(idx + 6 * k, q, sizeof q);
  }
  t3_geometry_set_index(geo, t3_attribute_new(T3_UINT16, idx, nq * 6, 1));
  free(idx);
  t3_material *m = t3_mesh_basic_material_new(0xffffff);
  m->vertex_colors = true;
  m->side = T3_DOUBLE_SIDE;
  if (map) {
    cw_res_texture_set_srgb(map, true);
    t3_material_set_map(m, cw_res_texture(cw_res_load(map, CW_RES_TEXTURE)));
  }
  t3_mesh *mesh = t3_mesh_new(geo, m);
  mesh->base.frustum_culled = false;
  cw_node n = cw_node_new("Node3D", name);
  cw_node_add_child(root, n);
  t3_object_add(cw_node3d_object(n), mesh);
  t3_release(mesh);
  t3_release(m);
  t3_release(geo);
  return geo;
}
// A separate indexed top face lets each bevel keep its specular colour.
static Finish finish(cw_node root, const char *name, const char *file) {
  t3_geometry *g = batch(root, name, 4 * WALL * 4, 4 * WALL, false, file);
  return (Finish){g, t3_attribute_f32(g->attributes[T3_ATTR_POSITION]), t3_attribute_f32(g->attributes[T3_ATTR_COLOR]),
                  t3_attribute_f32(g->attributes[T3_ATTR_UV]), 0};
}
static void surface(Finish *f, P p, float w, float d, float a, float u, float v, float du, float dv, P c) {
  if (f->count >= 4 * WALL) {
    overflow++;
    return;
  }
  int n = f->count++ * 4;
  for (int j = 0; j < 4; j++) {
    int k = n + j;
    float x = j == 1 || j == 2, z = j >= 2;
    float ca = cosf(a), sa = sinf(a), dx = w * (x - .5f), dz = d * (z - .5f);
    f->xyz[k * 3] = p.x + dx * ca - dz * sa;
    f->xyz[k * 3 + 1] = p.y + .15f;
    f->xyz[k * 3 + 2] = p.z + dx * sa + dz * ca;
    f->uv[k * 2] = u + x * du;
    f->uv[k * 2 + 1] = v + z * dv;
    f->rgb[k * 3] = c.x;
    f->rgb[k * 3 + 1] = c.y;
    f->rgb[k * 3 + 2] = c.z;
  }
}
static void submit(Finish *f) {
  f->geo->draw_count = f->count * 6;
  f->geo->attributes[T3_ATTR_POSITION]->version++;
  f->geo->attributes[T3_ATTR_COLOR]->version++;
  f->geo->attributes[T3_ATTR_UV]->version++;
}
bool arena_init(void *user) {
  (void)user;
  if (court)
    return true;
  cw_node root = cw_tree_root(cw_scene_app_tree());
  camera = cw_node_get(root, "Court/Camera");
  place_camera(0);
  court = batch(root, "Obsidian", (NX + 1) * (NZ + 1), NX * NZ, true, "court.png");
  float *p = t3_attribute_f32(court->attributes[T3_ATTR_POSITION]), *uv = t3_attribute_f32(court->attributes[T3_ATTR_UV]);
  floor_color = t3_attribute_f32(court->attributes[T3_ATTR_COLOR]);
  for (int j = 0; j <= NZ; j++)
    for (int i = 0; i <= NX; i++) {
      *p++ = i * STEP - 190;
      *p++ = 0;
      *p++ = j * STEP - 360;
      *uv++ = (float)i / NX;
      *uv++ = fminf(.999f, fmaxf(.001f, (j - 24.f) / 112.f));
    }
  solid = batch(root, "Strongholds", MAXQ * 4, MAXQ, false, NULL);
  stonework = finish(root, "StoneFaces", "blocks.png");
  enamel = finish(root, "ShieldFaces", "shields.png");
  cw_post_settings *ps = cw_pipeline_settings(cw_pipeline_of(cw_scene_app_tree()));
  ps->tonemap = CW_TONEMAP_NEUTRAL;
  ps->vignette = true;
  ps->vignette_intensity = .24f;
  pos = t3_attribute_f32(solid->attributes[T3_ATTR_POSITION]);
  col = t3_attribute_f32(solid->attributes[T3_ATTR_COLOR]);
  cw_debug_i32("arena.triangles", &triangles);
  cw_debug_i32("arena.overflow", &overflow);
  return true;
}
// Project contact shadows and coloured light onto the single unwrapped stone floor.
static void stamp(float x, float z, float w, float h, P color, float strength) {
  int ix = (int)((x + 190) / STEP), iz = (int)((z + 360) / STEP);
  int u = (int)(w / STEP) + 2, v = (int)(h / STEP) + 2;
  for (int j = iz - v; j <= iz + v; j++)
    for (int i = ix - u; i <= ix + u; i++) {
      if (i < 0 || i > NX || j < 0 || j > NZ)
        continue;
      float a = (i * STEP - 190 - x) / w, b = (j * STEP - 360 - z) / h, f = 1 - a * a - b * b;
      if (f <= 0)
        continue;
      float *p = floor_color + 3 * (i + j * (NX + 1));
      P c = lerp(V(p[0], p[1], p[2]), color, strength * f * f);
      p[0] = c.x;
      p[1] = c.y;
      p[2] = c.z;
    }
}
static void quad(P a, P b, P c, P d, P color) {
  if (count >= MAXQ) {
    overflow++;
    return;
  }
  int n = 12 * count++;
  P corners[] = {a, b, c, d};
  for (int i = 0; i < 4; i++, n += 3) {
    P p = corners[i];
    pos[n] = p.x;
    pos[n + 1] = p.y;
    pos[n + 2] = p.z;
    col[n] = color.x;
    col[n + 1] = color.y;
    col[n + 2] = color.z;
  }
}
static P offset(P p, float x, float y, float z, float ca, float sa) {
  return V(p.x + x * ca - z * sa, p.y + y, p.z + x * sa + z * ca);
}
// Chamfered masonry, with a narrow polished bevel around the upper face.
static void block(P p, float w, float h, float d, float angle, P color, float bevel) {
  float a = cosf(angle), b = sinf(angle);
  P lo[4], hi[4], top[4];
  for (int k = 0; k < 4; k++) {
    float x = k == 1 || k == 2 ? 1 : -1, z = k < 2 ? -1 : 1;
    lo[k] = offset(p, w * x * .5f, 0, d * z * .5f, a, b);
    hi[k] = plus(lo[k], V(0, h - bevel, 0));
    top[k] = offset(p, (w * .5f - bevel) * x, h, (d * .5f - bevel) * z, a, b);
  }
  for (int k = 0; k < 4; k++) {
    int j = (k + 1) % 4;
    float lum = .44f + .21f * ((lo[j].x - lo[k].x) * .62f + (lo[j].z - lo[k].z) * .78f) / (k % 2 ? d : w);
    quad(lo[k], lo[j], hi[j], hi[k], mul(color, lum));
    if (bevel > 0)
      quad(hi[k], hi[j], top[j], top[k], mul(color, .57f + 1.05f * (1 - lum)));
  }
  quad(top[0], top[1], top[2], top[3], color);
}
static void drum(P p, float r, float end, float h, int n, float phase, P color) {
  P t = plus(p, V(0, h, 0));
  for (int i = 0; i < n; i++) {
    float a = phase + TAU * i / n, b = a + TAU / n;
    P u = V(cosf(a), 0, sinf(a)), v = V(cosf(b), 0, sinf(b));
    P c = plus(t, mul(v, end)), d = plus(t, mul(u, end));
    float sun = .5f - .38f * cosf(a - .12f) + .15f * sinf(a * 3);
    quad(plus(p, mul(u, r)), plus(p, mul(v, r)), c, d, mul(color, sun));
    if (end > 0)
      quad(d, c, t, t, color);
  }
}
static void tower(float x, float z, float r, float h, int i) {
  P color = tint[i];
  drum(V(x, 1, z), r * 1.2f, r, h * .28f, 10, 0, dark);
  drum(V(x, h * .28f, z), r, r * .88f, h * .72f, 10, 0, lerp(color, light, .18f));
  drum(V(x, h, z), r * 1.17f, r * 1.22f, 5, 10, 0, brass);
  int sides = 6 + 2 * i;
  drum(V(x, h + 5, z), r * 1.23f, r * .54f, r * .91f, sides, 0, color);
  drum(V(x, h + 4 + r * .91f, z), r * .7f, r * .64f, 3, sides, 0, brass);
  drum(V(x, h + 5 + r * .91f, z), r * .55f, 0, r * .87f, sides, 0, lerp(color, light, .08f));
  drum(V(x, h + 5 + r * 1.78f, z), 3, 0, 10, 6, 0, light);
  for (int j = -1; j <= 1; j++)
    block(V(x + j * r * .48f, h * .46f, z + r * (j ? .79f : .94f)), 4, h * .32f, 3, 0, light, 0);
}
static void keep(int i) {
  Pt p = corner(i, KX, KY);
  float x = p.x, z = p.y;
  P c = tint[i];
  stamp(x + 20, z + 12, 155, 85, dark, .94f);
  block(V(x, 1, z), 167, 13, 80, 0, dark, 5);
  block(V(x, 14, z), 152, 6, 72, 0, brass, 2);
  block(V(x, 20, z), 132, 29, 55, 0, mul(c, .84f), 4);
  for (int s = -1; s <= 1; s += 2)
    tower(x + 65 * s, z, 20 + i, 34 + 6 * i, i);
  tower(x, z - 7, 33, 65, i);
  block(V(x, 20, z + 32), 32, 25, 8, 0, brass, 2);
  block(V(x, 20, z + 36), 21, 20, 6, 0, dark, 1);
  for (int j = -1; j < 2; j++)
    block(V(x + 6 * j, 20, z + 40), 2, 17, 1, 0, brass, 0);
  // A gold pennant flutters above each keep.
  float h = 131, dx = i == 0 || i == 3 ? 1 : -1;
  block(V(x, h - 5, z - 7), 2, 26, 2, 0, brass, 0);
  for (int k = 0; k < 6; k++) {
    float v = sinf(time_now * .095f + k * .68f + i) * 4;
    float w = sinf(time_now * .095f + (k + 1) * .68f + i) * 4;
    quad(V(x + dx * 7 * k, h + 22, z - 7 + v), V(x + dx * 7 * (k + 1), h + 22, z - 7 + w),
         V(x + dx * 7 * (k + 1), h + 5 + 2 * (k + 1), z - 7 + w), V(x + dx * 7 * k, h + 5 + 2 * k, z - 7 + v),
         k == 0 || k == 5 ? light : c);
  }
}
float wall_top(int j) { return 25 + ((j * 37 + j / 7 * 13) % 9) + (j / 14 == 0 ? 5 : 0); }
static void fort(int i) {
  const Lord *l = &game->l[i];
  P c = tint[i];
  if (!l->alive)
    return;
  keep(i);
  for (int j = 0; j < WALL; j++) {
    const Stone *b = &l->wall[j];
    float x = b->p.x, z = b->p.y;
    if (!b->hp) {
      if (b->hit) {
        float t = (22 - b->hit) / 22.f;
        for (int k = 0; k < 4; k++) {
          float a = k * 2.4f + j * 1.7f, r = t * (48 + k * 14), sz = 14 * (1 - t) + 2;
          P p = V(x + r * cosf(a), 2 + (1 - t) * (26 + t * (125 + k * 37)), z + r * sinf(a));
          block(p, sz, sz * .8f, sz * .72f, a + t * 7, k == 0 ? brass : c, 1);
          stamp(p.x, p.z, 24, 15, dark, .45f * (1 - t));
        }
      }
      continue;
    }
    float y = wall_top(j), w = b->w - 1.4f, d = b->h - 1.6f;
    float dx = x - game->ball.x, dz = z - game->ball.y;
    float glow = 1 / (1 + .00022f * (dx * dx + dz * dz));
    P stone = plus(mul(c, .62f + .19f * sinf(7.2f * j + 2.1f * i)), mul(light, .019f + .55f * glow));
    stamp(x + 10, z + 8, w * 1.12f, d * 1.4f, dark, .93f);
    block(V(x, 1, z), w, y - 1, d, 0, mul(stone, .55f), 2);
    unsigned key = (j + 1) * 2654435761u + i * 33679u;
    key ^= key >> 15;
    key *= 2246822519u;
    key ^= key >> 13;
    float u = 50 + 482 * (key % 3) + (key >> 7) % 100, v = 63 + 266 * i + (key >> 14) % 40;
    float width = 290 + (key >> 18) % 45;
    if (key & 16) {
      u += width;
      width = -width;
    }
    float gain = 1.2f + .72f * (key & 15) / 15.f;
    P reflected = plus(V(gain, gain, gain), mul(light, glow * 4));
    surface(&stonework, V(x, y, z), w - 4, d - 4, 0, u / 1448, v / 1086, width / 1448, 120.f / 1086, reflected);
    if (j / 14 == 2 || j % 14 == 0) {
      block(V(x, y, z), w - 6, 3, 4, 0, brass, 1);
      for (int s = -1; s <= 1; s += 2)
        block(V(x + s * (w * .5f - 12), y + 3, z), 17, 10, d - 7, 0, lerp(stone, light, .13f), 2);
    } else if (!b->rune && (j + i) % 5 == 2)
      block(V(x, y, z), 10, 3, 10, .785f, brass, 1);
  }

  Shield q = l->shield;
  float a = atan2f(-q.n.x, q.n.y), len = q.length;
  P p = V(q.p.x, 6, q.p.y);
  float ca = cosf(a), sa = sinf(a);
  for (int k = -3; k <= 3; k++) {
    P v = offset(p, k * len / 7, 0, 0, ca, sa);
    stamp(v.x + 7, v.z + 11, 36, 32, dark, .9f);
    stamp(v.x, v.z, 67, 67, mul(c, 4), .37f);
  }
  block(p, len + 14, 19, 33, a, dark, 5);
  block(plus(p, V(0, 19, 0)), len + 12, 6, 32, a, brass, 2);
  block(plus(p, V(0, 25, 0)), len, 8, 26, a, l->fire ? V(1, .11, .01) : c, 2);
  surface(&enamel, plus(p, V(0, 33, 0)), len - 4, 22, a, .1f, (152 + 278 * i) / 1254.f, .8f, .094f, V(1.4, 1.4, 1.4));
  for (int side = -1; side <= 1; side += 2) {
    P cap = offset(p, side * (len * .5f - 5), 25, 0, ca, sa);
    block(cap, 12, 7, 30, a, light, 2);
  }
  drum(plus(p, V(0, 32, 0)), 16, 11, 5, 8, a, brass);
  drum(plus(p, V(0, 37, 0)), 11, 4, 7, 8, a, lerp(c, light, .36f));
}
static void sphere(P p, float r, P color) {
  for (int k = 0; k < 10; k++) {
    float lo = (k - 5) * TAU / 20, hi = lo + TAU / 20;
    for (int j = 0; j < 16; j++) {
      P q[4];
      for (int m = 0; m < 4; m++) {
        float a = (j + (m == 1 || m == 2)) * TAU / 16 + time_now * .07f, b = m < 2 ? lo : hi;
        q[m] = plus(p, mul(V(cosf(a) * cosf(b), sinf(b), sinf(a) * cosf(b)), r));
      }
      P n = mul(plus(q[0], mul(p, -1)), 1 / r);
      float f = fmaxf(0, .85f * n.y - .5f * n.x + .16f * n.z);
      quad(q[0], q[1], q[2], q[3], lerp(mul(color, .45f + f), V(1, 1, .91f), f * f));
    }
  }
}
void arena_frame(const Match *g, int time, bool title) {
  if (!court)
    return;
  stonework.count = enamel.count = count = overflow = 0;
  time_now = time;
  game = g;
  // Settle into a fixed angle before the first ball launches.
  float intro = !title && g->round == 1 && g->state == SERVE ? fmaxf(0, 1 - g->time / 85.f) : 0;
  place_camera(intro * intro * (3 - 2 * intro));
  for (int j = 0; j <= NZ; j++)
    for (int i = 0; i <= NX; i++) {
      float edge = fminf(1, fminf((110 - fabsf(i - 110.f)) / 17, (56 - fabsf(j - 80.f)) / 11));
      float *rgb = floor_color + 3 * (j * (NX + 1) + i);
      rgb[0] = rgb[1] = rgb[2] = 1.15f * fmaxf(0, edge);
    }
  if (!title) {
    for (int k = 0; k < 2; k++) {
      float x = k ? W + 9 : -9, z = k ? H + 9 : -9;
      block(V(x, 1, H * .5f), 18, 10, H + 34, 0, brass, 3);
      block(V(W * .5f, 1, z), W, 10, 18, 0, brass, 3);
      block(V(x, 11, H * .5f), 9, 4, H + 26, 0, dark, 1);
      block(V(W * .5f, 11, z), W, 4, 9, 0, dark, 1);
    }
    for (int i = 0; i < 4; i++)
      fort(i);
    for (int k = 0; k < ITEMS; k++) {
      const Orb *a = g->items + k;
      if (!a->kind)
        continue;
      P p = V(a->p.x, 38, a->p.y);
      stamp(p.x + 4, p.z + 11, 27, 21, dark, .84f);
      if (a->kind == SHOT) {
        float angle = atan2f(a->v.y, a->v.x);
        block(plus(p, V(0, -7, 0)), 42, 14, 17, angle, tint[a->from], 3);
        block(plus(p, V(0, -9, 0)), 17, 18, 20, angle, light, 3);
      } else {
        drum(plus(p, V(0, -15, 0)), 10, 22, 14, 6, time * .07f, brass);
        drum(plus(p, V(0, -1, 0)), 22, 12, 10, 6, time * .07f, tint[a->to]);
      }
    }
    if (g->state < RESULT) {
      float x = g->ball.x, z = g->ball.y;
      P c = g->owner < 0 ? brass : tint[g->owner];
      stamp(x, z, 160, 160, mul(c, 12), .8f);
      stamp(x + 8, z + 16, 32, 25, dark, .97f);
      sphere(V(x, 24, z), R + 2, lerp(c, light, .23f));
    }
  }
  submit(&stonework);
  submit(&enamel);
  triangles = 2 * (count + stonework.count + enamel.count);
  solid->draw_count = count * 6;
  solid->attributes[T3_ATTR_POSITION]->version++;
  solid->attributes[T3_ATTR_COLOR]->version++;
  court->attributes[T3_ATTR_COLOR]->version++;
}
