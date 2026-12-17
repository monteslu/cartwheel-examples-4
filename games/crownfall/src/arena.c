// Coordinates are shared with match.c. The playing plane is XZ and Y is height.
// Shared geometry batches keep draw count independent of the number of surviving stones.
#include "arena.h"
#include "cartwheel/render3d.h"
#include "champions.h"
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
static cw_node camera, key, flare, rim, embers;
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
static const P brass = {.88, .43, .09}, light = {1, .83, .42}, dark = {.002, .004, .008};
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
static float *norm, *pos, *col, *floor_color;
static int count, triangles, overflow;
static const Match *game;
static int time_now;
static t3_geometry *batch(cw_node root, const char *name, int nv, int nq, bool floor) {
  t3_geometry *geo = t3_geometry_new();
  float *zero = calloc(nv * 3, sizeof(float));
  t3_geometry_set_attribute(geo, T3_ATTR_POSITION, t3_attribute_new(T3_FLOAT32, zero, nv, 3));
  t3_geometry_set_attribute(geo, T3_ATTR_COLOR, t3_attribute_new(T3_FLOAT32, zero, nv, 3));
  t3_geometry_set_attribute(geo, T3_ATTR_NORMAL, t3_attribute_new(T3_FLOAT32, zero, nv, 3));
  free(zero);
  uint16_t *idx = malloc(nq * 6 * sizeof *idx);
  for (int k = 0; k < nq; k++) {
    int a = floor ? k + k / NX : k * 4, b = a + 1, c = floor ? a + NX + 2 : a + 2, d = floor ? c - 1 : a + 3;
    uint16_t q[] = {a, b, c, a, c, d};
    memcpy(idx + 6 * k, q, sizeof q);
  }
  t3_geometry_set_index(geo, t3_attribute_new(T3_UINT16, idx, nq * 6, 1));
  free(idx);
  t3_material *m = t3_mesh_physical_material_new(0xffffff);
  m->metalness = floor ? .22f : .32f;
  m->roughness = floor ? .45f : .26f;
  m->clearcoat = floor ? .075f : .74f;
  m->clearcoat_roughness = floor ? .52f : .175f;
  m->vertex_colors = true;
  m->side = T3_DOUBLE_SIDE;
  t3_mesh *mesh = t3_mesh_new(geo, m);
  mesh->base.frustum_culled = false;
  mesh->base.cast_shadow = !floor;
  mesh->base.receive_shadow = true;
  cw_node n = cw_node_new("Node3D", name);
  cw_node_add_child(root, n);
  t3_object_add(cw_node3d_object(n), mesh);
  t3_release(mesh);
  t3_release(m);
  t3_release(geo);
  return geo;
}

static float slate[(NX + 1) * (NZ + 1) * 3];
static float hash(int x, int y) {
  unsigned n = (unsigned)x * 2166136261u + (unsigned)y * 659471u;
  n = (n ^ (n >> 13)) * 2246822519u;
  return ((n ^ (n >> 16)) & 65535) / 65535.f;
}
static float cloud(float x, float y) {
  int i = floorf(x), j = floorf(y);
  float a = x - i, b = y - j;
  a *= a * (3 - 2 * a);
  b *= b * (3 - 2 * b);
  return (1 - b) * ((1 - a) * hash(i, j) + a * hash(i + 1, j)) + b * ((1 - a) * hash(i, j + 1) + a * hash(i + 1, j + 1));
}
bool arena_init(void *user) {
  (void)user;
  if (court)
    return true;
  cw_node root = cw_tree_root(cw_scene_app_tree());
  camera = cw_node_get(root, "Court/Camera");
  key = cw_node_get(root, "Court/Key");
  flare = cw_node_get(root, "Court/Flare");
  rim = cw_node_get(root, "Court/Rim");
  embers = cw_node_get(root, "Court/Embers");
  place_camera(0);
  court = batch(root, "Obsidian", (NX + 1) * (NZ + 1), NX * NZ, true);
  float *p = t3_attribute_f32(court->attributes[T3_ATTR_POSITION]);
  float *fn = t3_attribute_f32(court->attributes[T3_ATTR_NORMAL]);
  floor_color = t3_attribute_f32(court->attributes[T3_ATTR_COLOR]);
  for (int j = 0; j <= NZ; j++)
    for (int i = 0; i <= NX; i++) {
      *p++ = i * STEP - 190;
      *p++ = 0;
      *p++ = j * STEP - 360;

      float a = (i - 110) / 103.f, b = (j - 80) / 69.f;
      float v = cloud(i * .032f, j * .041f), m = cloud(i * .089f + v * 3, j * .10f - v * 2);
      float l = (.23f + .77f * fmaxf(0, 1 - a * a - b * b)) * (.45f + .48f * v + .29f * m + .11f * hash(i, j));
      float warp = cloud(i * .053f + j * .037f, j * .014f + v * 1.38f);
      float mineral = cloud(i * .012f + j * .041f + warp * .69f, j * .009f + m * .085f);
      float vein = expf(-46 * fabsf(mineral - .54f));
      l *= .52f + .63f * mineral + .4f * vein;
      *fn++ = (.5f - m) * .058f + vein * .021f;
      *fn++ = -1;
      *fn++ = (v - .5f) * .058f;
      float *q = slate + 3 * (i + j * (NX + 1));
      q[0] = .002f + .012f * l;
      q[1] = .004f + .055f * l;
      q[2] = .013f + .073f * l;
    }
  solid = batch(root, "Strongholds", MAXQ * 4, MAXQ, false);
  champions_init(root);
  cw_post_settings *ps = cw_pipeline_settings(cw_pipeline_of(cw_scene_app_tree()));
  ps->tonemap = CW_TONEMAP_NEUTRAL;
  ps->vignette = true;
  ps->vignette_intensity = .24f;
  ps->hdr = true;
  ps->msaa = 4;
  ps->bloom = true;
  ps->bloom_threshold = .82f;
  ps->bloom_intensity = .17f;
  ps->bloom_radius = 1.25f;
  ps->glints = true;
  ps->glint_points = 4;
  ps->glint_length = .044f;
  ps->glint_threshold = 2.05f;
  ps->glint_intensity = .062f;
  ps->ssao = true;
  ps->ssao_radius = 29;
  ps->ssao_intensity = 1.18f;
  norm = t3_attribute_f32(solid->attributes[T3_ATTR_NORMAL]);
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
  P u = plus(b, mul(a, -1)), v = plus(c, mul(a, -1));
  P nn = V(u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x);
  nn = mul(nn, 1 / sqrtf(fmaxf(.00000001f, nn.x * nn.x + nn.y * nn.y + nn.z * nn.z)));
  for (int i = 0; i < 4; i++, n += 3) {
    P p = corners[i];
    norm[n] = nn.x;
    norm[n + 1] = nn.y;
    norm[n + 2] = nn.z;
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
  drum(V(x, 36, z), 44, 40, 6, 12, 0, brass);
  block(V(x, 20, z + 32), 32, 25, 8, 0, brass, 2);
  block(V(x, 20, z + 36), 21, 20, 6, 0, dark, 1);
  for (int j = -1; j < 2; j++)
    block(V(x + 6 * j, 20, z + 40), 2, 17, 1, 0, brass, 0);
}
float wall_top(int j) { return 25 + ((j * 37 + j / 7 * 13) % 9) + (j / 14 == 0 ? 5 : 0); }
static void fort(int i) {
  const Lord *l = &game->l[i];
  P c = tint[i];
  if (!l->alive) {
    Pt q = corner(i, BUMPER * .5f - 5, BUMPER * .5f - 5);
    float a = i % 2 ? .785398f : -.785398f;
    block(V(q.x, 1, q.y), BUMPER * 1.41f, 24, 15, a, brass, 3);
    block(V(q.x, 25, q.y), BUMPER * 1.31f, 4, 8, a, light, 1);
    return;
  }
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

    float a = w * .5f - 2, depth = d * .5f - 2;
    P nw = V(x - a, y + .1f, z - depth), ne = V(x + a, y + .1f, z - depth), sw = V(x - a, y + .1f, z + depth),
      se = V(x + a, y + .1f, z + depth);
    P peak = V(x + a * ((int)(key % 17) - 8) * .08f, y + 1.6f, z + depth * ((int)(key % 9) - 4) * .11f);
    P face = mul(stone, .68f + .025f * (key % 21));
    quad(nw, ne, peak, peak, lerp(face, light, .095f));
    quad(ne, se, peak, peak, mul(face, .68f));
    quad(se, sw, peak, peak, mul(face, .84f));
    quad(sw, nw, peak, peak, lerp(face, light, .04f));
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
    stamp(v.x, v.z, 67, 67, mul(c, .24f), .37f);
  }
  block(p, len + 14, 19, 33, a, dark, 5);
  block(plus(p, V(0, 19, 0)), len + 12, 6, 32, a, brass, 2);
  block(plus(p, V(0, 25, 0)), len, 8, 26, a, l->fire ? V(1, .11, .01) : c, 2);

  for (int s = -1; s <= 1; s += 2) {
    P tip = offset(p, s * (len * .5f - 9), 34, 0, ca, sa);
    for (int k = -1; k <= 1; k += 2) {
      P v = offset(p, 12 * s, 34, k * 9, ca, sa), u = offset(p, (19 + 3 * i) * s, 37, 0, ca, sa);
      quad(v, u, tip, tip, k < 0 ? light : brass);
    }
  }
  block(offset(p, 0, 33, 0, ca, sa), 22, 4, 22, a + .7854f, light, 1);
  drum(offset(p, 0, 37, 0, ca, sa), 12, 5, 7, 4 + i, a, lerp(c, light, .19f));
  for (int side = -1; side <= 1; side += 2) {
    for (int j = -1; j <= 1; j += 2) {
      P stud = offset(p, side * (len * .5f - 5), 32, 8 * j, ca, sa);
      drum(stud, 3, 2, 2, 10, a, light);
    }
    P cap = offset(p, side * (len * .5f - 5), 25, 0, ca, sa);
    block(cap, 12, 7, 30, a, light, 2);
  }
}
static P spectrum(float t) {
  return V(.52f + .5f * cosf(t), .52f + .5f * cosf(t - TAU / 3), .52f + .5f * cosf(t + TAU / 3));
}
static void sphere(P p, float r, P color, bool rainbow) {
  for (int k = 0; k < 10; k++) {
    float lo = (k - 5) * TAU / 20, hi = lo + TAU / 20;
    for (int j = 0; j < 16; j++) {
      P q[4];
      for (int m = 0; m < 4; m++) {
        float a = (j + (m == 1 || m == 2)) * TAU / 16 + time_now * .07f, b = m < 2 ? lo : hi;
        q[m] = plus(p, mul(V(cosf(a) * cosf(b), sinf(b), sinf(a) * cosf(b)), r));
      }
      // Outward winding matches the smooth normals on the clear coat.
      P tmp = q[1];
      q[1] = q[3];
      q[3] = tmp;
      if (rainbow)
        color = spectrum(TAU * j / 16 + .7f * k - time_now * .09f);
      int start = count;
      quad(q[0], q[1], q[2], q[3], mul(color, rainbow ? 1.42f : 1.22f));
      if (start < count)
        for (int l = 0; l < 4; l++) {
          P nn = mul(plus(q[l], mul(p, -1)), 1 / r);
          int ix = 12 * start + 3 * l;
          norm[ix] = nn.x;
          norm[ix + 1] = nn.y;
          norm[ix + 2] = nn.z;
        }
    }
  }
}
Pt prop_point(const Orb *a) {
  Pt p = screen_at(a->p, 38);
  if (a->kind == MOLOTOV)
    p.y -= 94 * sinf(TAU * .5f * a->age / 85.f);
  return p;
}
// Keep a persistent light for the last impact and fade its energy between
// projectiles. Its world position makes the nearby wall and shield catch firelight.
static void firelight(const Match *g, bool title) {
  static Pt at;
  static float energy;
  static int life;
  static float peak;
  if (title || g->state == SERVE)
    life = 0, energy = 0;
  for (int j = 0; !title && j < g->count; j++) {
    Event e = g->events[j];
    if (e.kind == BLAST || e.kind == SHATTER || e.kind == FALL || (!life && e.kind == HIT)) {
      at = e.p;
      life = 24;
      peak = e.kind == HIT ? 63000 : 177000;
    }
  }
  float target = 0;
  if (life) {
    target = peak * sinf(life * TAU / 48);
    life--;
  } else if (!title) {
    for (int j = 0; j < ITEMS; j++) {
      const Orb *o = &g->items[j];
      if (o->kind == SHOT || o->kind == MOLOTOV) {
        at = o->p;
        target = 78000;
        break;
      }
    }
  }
  energy += .29f * (target - energy);
  cw_node3d_set_position(embers, V(at.x, 117, at.y));
  cw_node_set(embers, "energy", cw_val_float(1 + energy));
}
static P polar(float r, float a) { return V(W * .5f + r * cosf(a), r > 230 ? 3 : 1, H * .5f + r * sinf(a)); }
void arena_frame(const Match *g, int time, bool title, int art) {
  if (!court)
    return;
  count = overflow = 0;
  time_now = time;
  game = g;
  // Settle into a fixed angle before the first ball launches.
  float intro = !title && g->round == 1 && g->state == SERVE ? fmaxf(0, 1 - g->time / 85.f) : 0;
  place_camera(intro * intro * (3 - 2 * intro));

  firelight(g, title);
  float t = time * .018f;
  cw_node3d_set_position(key, V(-130, 1600, 260));
  cw_node3d_look_at(key, V(910, 0, 440), V(0, 1, 0));
  cw_node3d_set_position(flare, title ? V(750 + 600 * sinf(t * .6f), 1420, 1290) : V(g->ball.x, 105, g->ball.y));
  cw_node_set(flare, "energy", cw_val_float(title ? 540000 : g->charged ? 115000 : 65000));
  cw_node_set(flare, "range", cw_val_float(title ? 1800 : 390));
  cw_node3d_set_position(rim, title ? V(1400 + 500 * cosf(t * .76f), 1480, 530)
                                    : V(g->rainbow_ticks ? g->rainbow.ball.x : 900 + 540 * cosf(t * .41f),
                                        g->rainbow_ticks ? 95 : 360, g->rainbow_ticks ? g->rainbow.ball.y : 40));
  cw_node_set(rim, "energy", cw_val_float(title ? 810000 : g->rainbow_ticks ? 81000 : 165000));
  P hue = !title && g->rainbow_ticks ? spectrum(time * .097f) : V(.25f, .63f, 1);
  cw_node_set(rim, "color", cw_val_color(hue.x, hue.y, hue.z, 1));
  champions_frame(g, time, title, art, asinf(pitch_sin));
  memcpy(floor_color, slate, sizeof slate);
  if (title) {
    for (int i = 0; i < 4; i++) {
      Pt p = corner(i, 230, 140);
      stamp(p.x, p.y, 600, 480, mul(tint[i], .33f), .68f);
    }
  } else {
    P gold = V(.255, .163, .047), ink = V(.018, .032, .055);
    for (int j = 0; j < 128; j++) {
      float a = TAU * j / 128, b = TAU * (j + 1) / 128;
      for (int k = 0; k < 3; k++) {
        float r = k == 0 ? 192 : k == 1 ? 198 : 223, t = r + (k == 1 ? 12 : 2);
        quad(polar(r, a), polar(r, b), polar(t, b), polar(t, a), k == 1 ? ink : gold);
      }
    }
    for (int j = 0; j < 4; j++) {
      Pt q = corner(j, 1, 1);
      float a = atan2f(q.y - H * .5f, q.x - W * .5f);
      P center = polar(204, a);
      block(center, 16, 3, 16, a + TAU / 8, gold, 2);
      block(plus(center, V(0, 3, 0)), 11, 3, 11, a + TAU / 8, g->l[j].alive ? tint[j] : ink, 2);
    }
    for (int j = 0; j < 8; j++) {
      float a = TAU * j / 8;
      P c = V(W * .5f, 6, H * .5f), tip = polar(j % 2 ? 121 : 239, a);
      quad(c, polar(53, a - .39f), tip, tip, gold);
      quad(c, tip, polar(53, a + .39f), c, ink);
    }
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
      if (a->kind == SHOT || a->kind == MOLOTOV)
        stamp(p.x, p.z, 125, 105, V(.42, .065, .003), .69f);
    }
    if (g->state < RESULT) {
      float x = g->ball.x, z = g->ball.y;
      P c = g->owner < 0 ? brass : tint[g->owner];
      stamp(x, z, 160, 160, mul(c, .38f), .8f);
      stamp(x + 8, z + 16, 32, 25, dark, .97f);
      sphere(V(x, 24, z), R + 2, lerp(c, light, .23f), false);
      if (g->rainbow_ticks) {
        Pt p = g->rainbow.ball;
        stamp(p.x, p.y, 123, 123, mul(spectrum(time * .12f), .21f), .78f);
        sphere(V(p.x, 24, p.y), R + 2, light, true);
      }
    }
  }
  triangles = count * 2;
  solid->draw_count = count * 6;
  solid->attributes[T3_ATTR_NORMAL]->version++;
  solid->attributes[T3_ATTR_POSITION]->version++;
  solid->attributes[T3_ATTR_COLOR]->version++;
  court->attributes[T3_ATTR_COLOR]->version++;
}
