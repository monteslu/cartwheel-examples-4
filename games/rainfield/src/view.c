/* rainfield's 3D view (view.h).
 *
 *   the land     one heightfield mesh over the plot, four quads a cell: each cell a terrace of its height, its edges
 *                sloping into its neighbours'; moss on the flats, slate on the slopes, a faint band a height unit so
 *                heights read; wet ground darker; a hole a shaft into the rock; the cells a coming tremor will lower
 *                glowing ember red, swelling and fading
 *   the rock     the plot's sides and the hanging rock under it, made once
 *   the water    a second heightfield on the same grid, drawn only over wet cells and their shores, its surface at each
 *                body's level (the land cuts the shoreline): clear water that refracts the ground under it
 *                (MeshPhysicalMaterial transmission) and mirrors the dusk sky, rippled by a scrolling normal map
 *   the piece    stone blocks (raise), down-pointing slate wedges (carve), a cloud, an ember with its own light, a
 *                breaker charge, a frost crystal; under it its footprint on the land, cell for cell, and faint
 *                columns down to it
 *   effects      rain streaks and their rings, steam over a boiled lake, sparks, leaks as streams over the rim (and a
 *                ring on the leaking cell), moonlilies on deep lakes, a veil of light over the island when the lakes
 *                are big */
#include "view.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "cartwheel/render3d.h"
#include "cartwheel/surface.h"
#include "three.h"

#define N RF_N
#define S 8                 /* subdivisions a cell */
#define G (N * S + 1)       /* grid vertices a side */
#define HALF (N * 0.5f)
#define MAX_STEAM 320
#define MAX_RAIN 260
#define MAX_RINGS 64
#define MAX_SPARK 160
#define MAX_STREAM 48
#define MAX_LILY 6
#define PI 3.14159265f

static float cell_x(float x) { return x - HALF + 0.5f; }
static void spark(float x, float y, float z, float r, float gc, float b, float speed);

typedef struct { float x, y, z, vx, vy, vz, t, life, size, r, gc, b; } particle;

static struct {
  cw_node root;
  t3_geometry *land_geo, *water_geo, *foot_geo;
  t3_mesh *land, *water, *foot;
  t3_material *land_mat, *water_mat, *foot_mat, *rock_mat;
  int land_version;
  float wd[N][N];     /* the water depth shown (eases toward the rules' water: a boiled lake goes down in steam) */
  float glow[N][N];   /* how much each cell glows as a coming tremor's */
  /* the piece */
  t3_object *piece;
  t3_mesh *blocks[4], *wedges[4], *puffs[7], *ember, *ember_halo, *breaker, *breaker_band, *frost;
  t3_material *block_mat, *wedge_mat, *cloud_mat, *ember_mat, *breaker_mat, *band_mat, *frost_mat, *column_mat;
  t3_mesh *columns[4];
  t3_object *ember_light;
  /* effects, each one instanced mesh */
  t3_instanced_mesh *steam_im, *rain_im, *ring_im, *spark_im, *stream_im, *leakring_im;
  particle steam[MAX_STEAM], rain[MAX_RAIN], ring[MAX_RINGS], spark[MAX_SPARK];
  int nsteam, nrain, nring, nspark, nstream;
  /* lilies and the veil */
  t3_object *lily[MAX_LILY];
  float lily_a[MAX_LILY], lily_x[MAX_LILY], lily_z[MAX_LILY];
  t3_mesh *veil;
  t3_geometry *veil_geo;
  float veil_a;
  t3_texture *ripples;
  /* the camera */
  cw_node cam;
  float yaw, yaw_goal;
  float eye[3], at[3];
  float time;
  uint32_t rng;
  bool water_tuned;
} V;

static float frand(void) {
  V.rng = V.rng * 1664525u + 1013904223u;
  return (float)(V.rng >> 8) / 16777216.0f;
}

/* ── helpers ─────────────────────────────────────────────────────────── */
static t3_color rgb(float r, float g, float b) { return (t3_color){ r, g, b }; }

static t3_mesh *add_mesh(t3_object *parent, t3_geometry *geo, t3_material *mat, bool cast) {
  t3_mesh *m = t3_mesh_new(geo, mat);
  m->base.cast_shadow = cast, m->base.receive_shadow = true;
  t3_object_add(parent, m);
  t3_release(m);
  return m;
}

static cw_node proc_node(const char *name, t3_mesh *m, bool cast) {
  cw_node n = cw_node_new("MeshInstance3D", name);
  cw_node_add_child(V.root, n);
  cw_node_set(n, "cast_shadow", cw_val_bool(cast));
  cw_node_set(n, "receive_shadow", cw_val_bool(true));
  cw_mesh3d_set_procedural(n, m);
  return n;
}

static float hash2(int x, int z) {
  uint32_t h = (uint32_t)(x * 73856093) ^ (uint32_t)(z * 19349663);
  h ^= h >> 13, h *= 0x5bd1e995u, h ^= h >> 15;
  return (float)(h & 0xffff) / 65535.0f;
}
/* smooth value noise over the plane */
static float vnoise(float x, float z) {
  int ix = (int)floorf(x), iz = (int)floorf(z);
  float fx = x - (float)ix, fz = z - (float)iz;
  fx = fx * fx * (3 - 2 * fx), fz = fz * fz * (3 - 2 * fz);
  float a = hash2(ix, iz), b = hash2(ix + 1, iz), c = hash2(ix, iz + 1), d = hash2(ix + 1, iz + 1);
  return a + (b - a) * fx + (c - a) * fz + (a - b - c + d) * fx * fz;
}

/* ── the land ────────────────────────────────────────────────────────── */
/* the cells a grid vertex touches (1, 2 or 4) */
static int vertex_cells(int i, int j, int *cx, int *cz) {
  int n = 0;
  int xs[2], zs[2], nx = 0, nz = 0;
  if (i % S == 0) {
    if (i / S - 1 >= 0) xs[nx++] = i / S - 1;
    if (i / S < N) xs[nx++] = i / S;
  } else xs[nx++] = i / S;
  if (j % S == 0) {
    if (j / S - 1 >= 0) zs[nz++] = j / S - 1;
    if (j / S < N) zs[nz++] = j / S;
  } else zs[nz++] = j / S;
  for (int a = 0; a < nx; a++)
    for (int b = 0; b < nz; b++) cx[n] = xs[a], cz[n] = zs[b], n++;
  return n;
}

static float vertex_height(const rf_game *g, int i, int j, bool *hole) {
  int cx[4], cz[4];
  int n = vertex_cells(i, j, cx, cz);
  float s = 0;
  int holes = 0;
  for (int k = 0; k < n; k++) s += rf_ground(g, cx[k], cz[k]), holes += g->hole[cz[k]][cx[k]];
  *hole = holes == n;
  return s / (float)n * RF_UNIT;
}

static void build_land(const rf_game *g) {
  float *pos = t3_attribute_f32(V.land_geo->attributes[T3_ATTR_POSITION]);
  for (int j = 0; j < G; j++)
    for (int i = 0; i < G; i++) {
      bool hole;
      float y = vertex_height(g, i, j, &hole);
      if (hole) y = -1.6f;
      /* a little relief so the moss is not a sheet of glass */
      y += (vnoise((float)i / S * 2.8f, (float)j / S * 2.8f) - 0.5f) * 0.035f;
      float *p = pos + (j * G + i) * 3;
      p[0] = (float)i / S - HALF, p[1] = y, p[2] = (float)j / S - HALF;
      float *u = t3_attribute_f32(V.land_geo->attributes[T3_ATTR_UV]) + (j * G + i) * 2;
      u[0] = p[0] * 0.45f, u[1] = p[2] * 0.45f + y * 0.6f; /* the slopes take the grain up their faces */
    }
  V.land_geo->attributes[T3_ATTR_UV]->version++;
  V.land_geo->attributes[T3_ATTR_POSITION]->version++;
  t3_geometry_compute_vertex_normals(V.land_geo);
  t3_geometry_compute_bounding_sphere(V.land_geo);
}

static void colour_land(const rf_game *g) {
  const float *pos = t3_attribute_f32(V.land_geo->attributes[T3_ATTR_POSITION]);
  const float *nor = t3_attribute_f32(V.land_geo->attributes[T3_ATTR_NORMAL]);
  float *col = t3_attribute_f32(V.land_geo->attributes[T3_ATTR_COLOR]);
  float pulse = 0.5f + 0.5f * sinf(V.time * 2.4f); /* about 0.4 Hz: swells and fades */
  for (int j = 0; j < G; j++)
    for (int i = 0; i < G; i++) {
      int k = j * G + i;
      float y = pos[k * 3 + 1], ny = nor[k * 3 + 1];
      float wx = (float)i / S, wz = (float)j / S;
      float n = vnoise(wx * 1.8f + 11, wz * 1.8f) * 0.6f + vnoise(wx * 7.0f, wz * 7.0f + 3) * 0.4f, n2 = vnoise(wx * 6.8f, wz * 6.8f + 5);
      /* slate (slopes) and moss (flats) */
      float slate[3] = { 0.40f + 0.07f * n2, 0.38f + 0.06f * n2, 0.42f + 0.07f * n2 };
      float moss[3] = { 0.17f + 0.08f * n, 0.36f + 0.10f * n, 0.10f + 0.03f * n };
      float flat = ny > 0.93f ? 1 : ny < 0.75f ? 0 : (ny - 0.75f) / 0.18f;
      float c[3];
      for (int q = 0; q < 3; q++) c[q] = slate[q] + (moss[q] - slate[q]) * flat;
      /* a faint band a height unit: higher terraces a touch lighter and warmer, every other one a shade apart */
      float units = y / RF_UNIT;
      int band = (int)floorf(units + 0.5f);
      float lift = 1.0f + 0.07f * (float)(band > 0 ? band : 0) + ((band & 1) ? 0.05f : 0);
      c[0] *= lift * (1 + 0.02f * (float)band), c[1] *= lift, c[2] *= lift;
      if (y < -0.5f) c[0] = c[1] = c[2] = 0.02f; /* a hole's shaft */
      /* wet ground darker; the tremor's cells glowing */
      int cx[4], cz[4];
      int nc = vertex_cells(i, j, cx, cz);
      float wet = 0, glow = 0;
      for (int a = 0; a < nc; a++) {
        wet = fmaxf(wet, fminf(1, V.wd[cz[a]][cx[a]] * 4));
        glow = fmaxf(glow, V.glow[cz[a]][cx[a]]);
      }
      /* crevices: a vertex lower than the ground round it (the foot of a wall) is shaded, so terraces read crisp */
      {
        int i0 = i > 2 ? i - 2 : 0, i1 = i < G - 3 ? i + 2 : G - 1, j0 = j > 2 ? j - 2 : 0, j1 = j < G - 3 ? j + 2 : G - 1;
        float around = (pos[(j * G + i0) * 3 + 1] + pos[(j * G + i1) * 3 + 1] + pos[(j0 * G + i) * 3 + 1] + pos[(j1 * G + i) * 3 + 1]) * 0.25f;
        float cav = fminf(1, fmaxf(0, (around - y) * 4.0f));
        float ridge = fminf(1, fmaxf(0, (y - around) * 4.0f));
        float ao = 1 - 0.45f * cav;
        c[0] *= ao * (1 + 0.15f * ridge), c[1] *= ao * (1 + 0.15f * ridge), c[2] *= ao * (1 + 0.12f * ridge);
      }
      float dk = 1 - 0.45f * wet;
      c[0] *= dk, c[1] *= dk * 0.97f, c[2] *= dk * 0.95f;
      if (glow > 0) {
        float e = glow * (0.45f + 0.55f * pulse);
        c[0] += (0.95f - c[0]) * e * 0.8f, c[1] += (0.30f - c[1]) * e * 0.7f, c[2] += (0.10f - c[2]) * e * 0.7f;
      }
      col[k * 3] = c[0] * 1.25f, col[k * 3 + 1] = c[1] * 1.25f, col[k * 3 + 2] = c[2] * 1.25f;
    }
  V.land_geo->attributes[T3_ATTR_COLOR]->version++;
}

static t3_geometry *grid_geometry(bool with_colour, bool with_uv) {
  t3_geometry *geo = t3_geometry_new();
  float *zero = calloc((size_t)G * G * 3, sizeof(float));
  t3_geometry_set_attribute(geo, T3_ATTR_POSITION, t3_attribute_new(T3_FLOAT32, zero, G * G, 3));
  t3_geometry_set_attribute(geo, T3_ATTR_NORMAL, t3_attribute_new(T3_FLOAT32, zero, G * G, 3));
  if (with_colour) t3_geometry_set_attribute(geo, T3_ATTR_COLOR, t3_attribute_new(T3_FLOAT32, zero, G * G, 3));
  if (with_uv) t3_geometry_set_attribute(geo, T3_ATTR_UV, t3_attribute_new(T3_FLOAT32, zero, G * G, 2));
  free(zero);
  uint16_t *idx = malloc(sizeof(uint16_t) * (G - 1) * (G - 1) * 6);
  int n = 0;
  /* quads in cell order (a cell's S x S quads together), so the water can draw a cell at a time */
  for (int cz = 0; cz < N; cz++)
    for (int cx = 0; cx < N; cx++)
      for (int b = 0; b < S; b++)
        for (int a = 0; a < S; a++) {
          int i = cx * S + a, j = cz * S + b;
          uint16_t v0 = (uint16_t)(j * G + i), v1 = (uint16_t)(j * G + i + 1), v2 = (uint16_t)((j + 1) * G + i), v3 = (uint16_t)((j + 1) * G + i + 1);
          /* alternate the diagonal so slopes do not lean one way */
          if (((i + j) & 1) == 0) idx[n++] = v0, idx[n++] = v2, idx[n++] = v1, idx[n++] = v1, idx[n++] = v2, idx[n++] = v3;
          else idx[n++] = v0, idx[n++] = v2, idx[n++] = v3, idx[n++] = v0, idx[n++] = v3, idx[n++] = v1;
        }
  t3_geometry_set_index(geo, t3_attribute_new(T3_UINT16, idx, n, 1));
  free(idx);
  return geo;
}

/* the plot's sides and the hanging rock: rings of vertices from the rim down to a point far under it */
static void build_rock(void) {
  enum { AROUND = 96, RINGS = 9 };
  int nv = AROUND * RINGS + 1;
  float *pos = malloc(sizeof(float) * 3 * (size_t)nv), *col = malloc(sizeof(float) * 3 * (size_t)nv);
  for (int r = 0; r < RINGS; r++) {
    float t = (float)r / (RINGS - 1);
    for (int a = 0; a < AROUND; a++) {
      /* the rim: walk the square's edge */
      float u = (float)a / AROUND * 4, ex, ez;
      int side = (int)u;
      float f = u - (float)side;
      if (side == 0) ex = -HALF + f * N, ez = -HALF;
      else if (side == 1) ex = HALF, ez = -HALF + f * N;
      else if (side == 2) ex = HALF - f * N, ez = HALF;
      else ex = -HALF, ez = HALF - f * N;
      float ang = atan2f(ez, ex);
      float y, rad;
      float noise = vnoise(cosf(ang) * 3 + 7, sinf(ang) * 3 + (float)r * 0.8f) - 0.5f;
      if (r == 0) y = -0.02f, rad = 1;
      else if (r == 1) y = -0.9f - noise * 0.2f, rad = 1.0f + 0.04f * noise;
      else {
        /* the hanging rock narrows to a point, lumpy */
        float k = (t - 0.125f) / 0.875f;
        y = -0.9f - k * 7.5f + noise * 0.5f;
        rad = (1 - powf(k, 0.8f)) * (0.95f + 0.25f * noise);
      }
      float *p = pos + (r * AROUND + a) * 3;
      p[0] = ex * rad, p[1] = y, p[2] = ez * rad;
      float shade = 0.22f + 0.10f * (vnoise((float)a * 0.5f, (float)r * 1.3f) - 0.5f) - 0.06f * t;
      float *c = col + (r * AROUND + a) * 3;
      c[0] = shade * 1.05f, c[1] = shade * 0.97f, c[2] = shade * 1.08f;
      if (r == 1) c[0] = 0.14f, c[1] = 0.22f, c[2] = 0.09f; /* moss hanging over the lip */
    }
  }
  pos[(nv - 1) * 3] = 0.3f, pos[(nv - 1) * 3 + 1] = -9.2f, pos[(nv - 1) * 3 + 2] = -0.2f;
  col[(nv - 1) * 3] = col[(nv - 1) * 3 + 1] = col[(nv - 1) * 3 + 2] = 0.1f;
  int ni = (RINGS - 1) * AROUND * 6 + AROUND * 3;
  uint16_t *idx = malloc(sizeof(uint16_t) * (size_t)ni);
  int n = 0;
  for (int r = 0; r + 1 < RINGS; r++)
    for (int a = 0; a < AROUND; a++) {
      int b = (a + 1) % AROUND;
      uint16_t v0 = (uint16_t)(r * AROUND + a), v1 = (uint16_t)(r * AROUND + b), v2 = (uint16_t)((r + 1) * AROUND + a), v3 = (uint16_t)((r + 1) * AROUND + b);
      idx[n++] = v0, idx[n++] = v1, idx[n++] = v2, idx[n++] = v1, idx[n++] = v3, idx[n++] = v2;
    }
  for (int a = 0; a < AROUND; a++) {
    int b = (a + 1) % AROUND;
    idx[n++] = (uint16_t)((RINGS - 1) * AROUND + a), idx[n++] = (uint16_t)((RINGS - 1) * AROUND + b), idx[n++] = (uint16_t)(nv - 1);
  }
  t3_geometry *geo = t3_geometry_new();
  t3_geometry_set_attribute(geo, T3_ATTR_POSITION, t3_attribute_new(T3_FLOAT32, pos, nv, 3));
  t3_geometry_set_attribute(geo, T3_ATTR_COLOR, t3_attribute_new(T3_FLOAT32, col, nv, 3));
  t3_geometry_set_index(geo, t3_attribute_new(T3_UINT16, idx, n, 1));
  t3_geometry_compute_vertex_normals(geo);
  free(pos), free(col), free(idx);
  t3_mesh *m = t3_mesh_new(geo, V.rock_mat);
  t3_release(geo);
  cw_node node = proc_node("Rock", m, true);
  cw_node_set(node, "static", cw_val_bool(true));
  t3_release(m);
}

/* ── the water ───────────────────────────────────────────────────────── */
static void build_water(const rf_game *g) {
  /* each cell's level: its own surface when wet; a dry cell beside water takes the water's level (the land cuts it) */
  float lvl[N][N];
  bool on[N][N];
  for (int z = 0; z < N; z++)
    for (int x = 0; x < N; x++) {
      float d = V.wd[z][x];
      on[z][x] = d > 0.1f && !g->hole[z][x];
      lvl[z][x] = on[z][x] ? (rf_ground(g, x, z) * RF_UNIT + fmaxf(d * RF_UNIT, 0.03f)) : -100;
    }
  float shore[N][N];
  for (int z = 0; z < N; z++)
    for (int x = 0; x < N; x++) {
      shore[z][x] = -100;
      if (on[z][x]) continue;
      for (int dz = -1; dz <= 1; dz++)
        for (int dx = -1; dx <= 1; dx++) {
          int nx = x + dx, nz = z + dz;
          if (nx < 0 || nz < 0 || nx >= N || nz >= N || !on[nz][nx]) continue;
          shore[z][x] = fmaxf(shore[z][x], lvl[nz][nx]);
        }
    }
  float *pos = t3_attribute_f32(V.water_geo->attributes[T3_ATTR_POSITION]);
  float *uv = t3_attribute_f32(V.water_geo->attributes[T3_ATTR_UV]);
  t3_attribute *da = t3_geometry_get_named_attribute(V.water_geo, "depth");
  float *dep = t3_attribute_f32(da);
  da->version++;
  for (int j = 0; j < G; j++)
    for (int i = 0; i < G; i++) {
      int cx[4], cz[4];
      int n = vertex_cells(i, j, cx, cz);
      float y = -100, lo = 100;
      for (int k = 0; k < n; k++) {
        float l = on[cz[k]][cx[k]] ? lvl[cz[k]][cx[k]] : shore[cz[k]][cx[k]];
        y = fmaxf(y, l);
        lo = fminf(lo, rf_ground(g, cx[k], cz[k]) * RF_UNIT);
      }
      if (y < -50) y = lo - 0.2f;
      bool hole;
      float ground = vertex_height(g, i, j, &hole);
      dep[j * G + i] = fmaxf(0, y - ground);
      float *p = pos + (j * G + i) * 3;
      float wx = (float)i / S - HALF, wz = (float)j / S - HALF;
      p[0] = wx, p[1] = y, p[2] = wz;
      uv[(j * G + i) * 2] = wx * 0.55f + V.time * 0.02f, uv[(j * G + i) * 2 + 1] = wz * 0.55f + V.time * 0.013f;
    }
  V.water_geo->attributes[T3_ATTR_POSITION]->version++;
  V.water_geo->attributes[T3_ATTR_UV]->version++;
  /* the index: the cells that draw water, front to back does not matter (one surface) */
  t3_attribute *ia = V.water_geo->index;
  uint16_t *idx = (uint16_t *)ia->array;
  static uint16_t *all;
  static int all_n;
  if (!all) {
    all_n = ia->count;
    all = malloc(sizeof(uint16_t) * (size_t)all_n);
    memcpy(all, idx, sizeof(uint16_t) * (size_t)all_n);
  }
  int n = 0, per = S * S * 6;
  for (int z = 0; z < N; z++)
    for (int x = 0; x < N; x++) {
      if (!on[z][x] && shore[z][x] < -50) continue;
      memcpy(idx + n, all + (z * N + x) * per, sizeof(uint16_t) * (size_t)per);
      n += per;
    }
  ia->version++;
  V.water_geo->draw_start = 0, V.water_geo->draw_count = n;
  V.water->base.visible = n > 0;
  t3_geometry_compute_vertex_normals(V.water_geo);
  t3_geometry_compute_bounding_sphere(V.water_geo);
}

/* a tiling grain for the land: moss tufts and stone grit, multiplied into its colours */
static t3_texture *grain_texture(void) {
  enum { R = 256 };
  uint8_t *px = malloc(R * R * 4);
  for (int y = 0; y < R; y++)
    for (int x = 0; x < R; x++) {
      float v = 0, amp = 0.5f, tot = 0;
      for (int o = 0; o < 5; o++) {
        int per = 8 << o; /* tiling: the lattice wraps at the texture's edge */
        float fx = (float)x / R * per, fy = (float)y / R * per;
        int ix = (int)fx, iy = (int)fy;
        float tx = fx - ix, ty = fy - iy;
        tx = tx * tx * (3 - 2 * tx), ty = ty * ty * (3 - 2 * ty);
        float a = hash2(ix % per, iy % per), b = hash2((ix + 1) % per, iy % per), c = hash2(ix % per, (iy + 1) % per), d = hash2((ix + 1) % per, (iy + 1) % per);
        v += (a + (b - a) * tx + (c - a) * ty + (a - b - c + d) * tx * ty) * amp, tot += amp, amp *= 0.6f;
      }
      v /= tot;
      float g = 0.62f + 0.38f * v;
      uint8_t *p = px + (y * R + x) * 4;
      p[0] = (uint8_t)lroundf(g * 255), p[1] = (uint8_t)lroundf(fminf(1, g * 1.02f) * 255), p[2] = (uint8_t)lroundf(g * 0.97f * 255), p[3] = 255;
    }
  t3_texture *t = t3_data_texture_new(R, R, px);
  free(px);
  t->wrap_s = t->wrap_t = T3_REPEAT;
  t->mag_filter = T3_LINEAR, t->min_filter = T3_LINEAR_MIPMAP_LINEAR;
  t->generate_mipmaps = true, t->anisotropy = 8;
  return t;
}

/* a tiling normal map of soft ripples */
static t3_texture *ripple_texture(void) {
  enum { R = 128 };
  uint8_t *px = malloc(R * R * 4);
  float hgt[R][R];
  for (int y = 0; y < R; y++)
    for (int x = 0; x < R; x++) {
      float u = (float)x / R * 2 * PI, v = (float)y / R * 2 * PI;
      hgt[y][x] = sinf(u * 3 + sinf(v * 2) * 1.3f) * 0.5f + sinf(v * 5 + u * 2) * 0.3f + sinf((u - v) * 7) * 0.15f + sinf(u * 11 + v * 4) * 0.08f;
    }
  for (int y = 0; y < R; y++)
    for (int x = 0; x < R; x++) {
      float dx = hgt[y][(x + 1) % R] - hgt[y][(x + R - 1) % R], dy = hgt[(y + 1) % R][x] - hgt[(y + R - 1) % R][x];
      float nx = -dx * 0.9f, ny = -dy * 0.9f, nz = 1, l = sqrtf(nx * nx + ny * ny + nz * nz);
      uint8_t *p = px + (y * R + x) * 4;
      p[0] = (uint8_t)lroundf((nx / l * 0.5f + 0.5f) * 255), p[1] = (uint8_t)lroundf((ny / l * 0.5f + 0.5f) * 255);
      p[2] = (uint8_t)lroundf((nz / l * 0.5f + 0.5f) * 255), p[3] = 255;
    }
  t3_texture *t = t3_data_texture_new(R, R, px);
  free(px);
  t->wrap_s = t->wrap_t = T3_REPEAT;
  t->mag_filter = T3_LINEAR, t->min_filter = T3_LINEAR_MIPMAP_LINEAR;
  t->generate_mipmaps = true;
  return t;
}

/* ── the footprint ───────────────────────────────────────────────────── */
static void build_foot(const rf_game *g, bool show) {
  const rf_piece *p = &g->cur;
  float *pos = t3_attribute_f32(V.foot_geo->attributes[T3_ATTR_POSITION]);
  int n = show ? p->n : 0;
  for (int c = 0; c < 4; c++) {
    float x0 = 0, z0 = 0, y = -50;
    if (c < n) {
      int x = p->cx[c], z = p->cz[c];
      x0 = (float)x - HALF, z0 = (float)z - HALF;
      y = rf_surface(g, x, z) * RF_UNIT + 0.035f;
      if (g->hole[z][x]) y = rf_ground(g, x, z) * RF_UNIT + 0.035f;
    }
    /* an inset square a cell, 2 x 2 quads, so it sits on the terrace inside the slopes */
    const float in = 0.1f;
    float xs[3] = { x0 + in, x0 + 0.5f, x0 + 1 - in }, zs[3] = { z0 + in, z0 + 0.5f, z0 + 1 - in };
    for (int b = 0; b < 3; b++)
      for (int a = 0; a < 3; a++) {
        float *v = pos + (c * 9 + b * 3 + a) * 3;
        v[0] = xs[a], v[1] = y, v[2] = zs[b];
      }
  }
  V.foot_geo->attributes[T3_ATTR_POSITION]->version++;
  t3_geometry_compute_bounding_sphere(V.foot_geo);
  V.foot->base.visible = n > 0;
}

static t3_geometry *foot_geometry(void) {
  t3_geometry *geo = t3_geometry_new();
  float zero[36 * 3] = { 0 }, nor[36 * 3];
  for (int i = 0; i < 36; i++) nor[i * 3] = 0, nor[i * 3 + 1] = 1, nor[i * 3 + 2] = 0;
  t3_geometry_set_attribute(geo, T3_ATTR_POSITION, t3_attribute_new(T3_FLOAT32, zero, 36, 3));
  t3_geometry_set_attribute(geo, T3_ATTR_NORMAL, t3_attribute_new(T3_FLOAT32, nor, 36, 3));
  uint16_t idx[4 * 4 * 6];
  int n = 0;
  for (int c = 0; c < 4; c++)
    for (int b = 0; b < 2; b++)
      for (int a = 0; a < 2; a++) {
        uint16_t v0 = (uint16_t)(c * 9 + b * 3 + a), v1 = (uint16_t)(v0 + 1), v2 = (uint16_t)(v0 + 3), v3 = (uint16_t)(v0 + 4);
        idx[n++] = v0, idx[n++] = v2, idx[n++] = v1, idx[n++] = v1, idx[n++] = v2, idx[n++] = v3;
      }
  t3_geometry_set_index(geo, t3_attribute_new(T3_UINT16, idx, n, 1));
  return geo;
}

/* ── the pieces ──────────────────────────────────────────────────────── */
static t3_material *standard(t3_color c, float rough, float metal, t3_color emissive, float ei) {
  t3_material *m = t3_mesh_standard_material_new(0xffffff);
  m->color = c, m->roughness = rough, m->metalness = metal, m->emissive = emissive, m->emissive_intensity = ei;
  return m;
}

static void build_pieces(void) {
  V.piece = t3_group_new();
  cw_node pn = cw_node_new("Node3D", "Piece");
  cw_node_add_child(V.root, pn);
  t3_object_add(cw_node3d_object(pn), V.piece);
  t3_release(V.piece);
  V.block_mat = standard(rgb(0.34f, 0.31f, 0.33f), 0.7f, 0, rgb(1.0f, 0.55f, 0.18f), 0.0f);
  V.wedge_mat = standard(rgb(0.16f, 0.13f, 0.22f), 0.35f, 0.1f, rgb(0.55f, 0.35f, 1.0f), 0.0f);
  V.cloud_mat = standard(rgb(0.78f, 0.80f, 0.86f), 0.95f, 0, rgb(0.25f, 0.35f, 0.55f), 0.3f);
  V.ember_mat = standard(rgb(1.0f, 0.45f, 0.12f), 0.4f, 0, rgb(1.0f, 0.36f, 0.06f), 1.4f);
  V.breaker_mat = standard(rgb(0.12f, 0.12f, 0.13f), 0.3f, 0.85f, rgb(0, 0, 0), 0);
  V.band_mat = standard(rgb(0.9f, 0.2f, 0.12f), 0.4f, 0, rgb(1.0f, 0.12f, 0.06f), 2.0f);
  V.frost_mat = standard(rgb(0.75f, 0.92f, 1.0f), 0.08f, 0.1f, rgb(0.35f, 0.75f, 1.0f), 1.2f);
  V.column_mat = t3_mesh_basic_material_new(0xffffff);
  V.column_mat->transparent = true, V.column_mat->opacity = 0.10f, V.column_mat->depth_write = false, V.column_mat->blending = 2;
  t3_geometry *box = t3_box_geometry_new(0.9f, RF_UNIT * 0.95f, 0.9f, 1, 1, 1);
  t3_geometry *wedge = t3_cone_geometry_new(0.5f, 0.75f, 4, 1, false);
  t3_geometry_rotate_x(wedge, PI); /* the point down */
  t3_geometry_rotate_y(wedge, PI * 0.25f);
  t3_geometry *ball = t3_sphere_geometry_new(1, 24, 16);
  t3_geometry *crystal = t3_octahedron_geometry_new(0.45f, 0);
  t3_geometry *band = t3_torus_geometry_new(0.36f, 0.06f, 10, 28, 2 * PI);
  t3_geometry *col = t3_cylinder_geometry_new(0.06f, 0.06f, 1, 8, 1, true);
  for (int i = 0; i < 4; i++) {
    V.blocks[i] = add_mesh((t3_object *)V.piece, box, V.block_mat, true);
    V.wedges[i] = add_mesh((t3_object *)V.piece, wedge, V.wedge_mat, true);
    V.columns[i] = add_mesh((t3_object *)V.piece, col, V.column_mat, false);
  }
  for (int i = 0; i < 7; i++) V.puffs[i] = add_mesh((t3_object *)V.piece, ball, V.cloud_mat, true);
  V.ember = add_mesh((t3_object *)V.piece, ball, V.ember_mat, false);
  {
    t3_material *h = t3_mesh_basic_material_new(0xff6a20);
    h->transparent = true, h->depth_write = false, h->blending = 2, h->opacity = 0.35f;
    V.ember_halo = add_mesh((t3_object *)V.piece, ball, h, false);
    V.ember_halo->base.cast_shadow = false;
    t3_release(h);
  }
  V.breaker = add_mesh((t3_object *)V.piece, ball, V.breaker_mat, true);
  V.breaker_band = add_mesh((t3_object *)V.piece, band, V.band_mat, false);
  V.frost = add_mesh((t3_object *)V.piece, crystal, V.frost_mat, true);
  t3_release(box), t3_release(wedge), t3_release(ball), t3_release(crystal), t3_release(band), t3_release(col);
  V.ember_light = (t3_object *)t3_point_light_new(0xff7a2a, 0, 7, 2);
  t3_object_add((t3_object *)V.piece, V.ember_light);
  t3_release(V.ember_light);
}

static void hide_piece_parts(void) {
  for (int i = 0; i < 4; i++) V.blocks[i]->base.visible = V.wedges[i]->base.visible = V.columns[i]->base.visible = false;
  for (int i = 0; i < 7; i++) V.puffs[i]->base.visible = false;
  V.ember->base.visible = V.ember_halo->base.visible = V.breaker->base.visible = V.breaker_band->base.visible = V.frost->base.visible = false;
  ((t3_light *)V.ember_light)->intensity = 0;
}

static void frame_piece(const rf_game *g, float alpha, bool show) {
  hide_piece_parts();
  if (!show || g->state != RF_PLAY) return;
  const rf_piece *p = &g->cur;
  float fall = p->fast ? 0.45f : rf_fall_speed(g) / RF_TPS;
  float land = rf_landing_y(g, p);
  float yu = fmaxf(land, p->y - fall * alpha);
  float y = yu * RF_UNIT;
  float t = V.time;
  for (int i = 0; i < p->n && p->kind <= RF_CLOUD; i++) {
    float x = cell_x((float)p->cx[i]), z = cell_x((float)p->cz[i]);
    /* the column from the piece down to its footprint */
    float ly = rf_surface(g, p->cx[i], p->cz[i]) * RF_UNIT;
    float len = y - ly;
    if (len > 0.05f) {
      t3_mesh *c = V.columns[i];
      c->base.visible = true;
      t3_object_set_position(c, x, ly + len * 0.5f, z);
      t3_object_set_scale(c, 1, len, 1);
    }
  }
  switch (p->kind) {
  case RF_RAISE:
    for (int i = 0; i < p->n; i++) {
      t3_mesh *b = V.blocks[i];
      b->base.visible = true;
      t3_object_set_position(b, cell_x((float)p->cx[i]), y + RF_UNIT * 0.5f, cell_x((float)p->cz[i]));
    }
    V.block_mat->emissive_intensity = 0.35f + 0.15f * sinf(t * 2.0f);
    break;
  case RF_CARVE:
    for (int i = 0; i < p->n; i++) {
      t3_mesh *w = V.wedges[i];
      w->base.visible = true;
      t3_object_set_position(w, cell_x((float)p->cx[i]), y + 0.375f, cell_x((float)p->cz[i]));
    }
    V.wedge_mat->emissive_intensity = 0.4f + 0.15f * sinf(t * 2.0f);
    break;
  case RF_CLOUD: {
    float mx = 0, mz = 0;
    for (int i = 0; i < p->n; i++) mx += cell_x((float)p->cx[i]), mz += cell_x((float)p->cz[i]);
    mx /= (float)p->n, mz /= (float)p->n;
    bool line = p->n == 3;
    float ax = 0, az = 0;
    if (line) ax = (float)(p->cx[2] - p->cx[0]) * 0.5f, az = (float)(p->cz[2] - p->cz[0]) * 0.5f;
    for (int i = 0; i < 7; i++) {
      float a = (float)i / 7 * 2 * PI + t * 0.3f;
      float r = i == 0 ? 0 : 0.55f;
      float px = mx + cosf(a) * r, pz = mz + sinf(a) * r;
      if (line) px = mx + ax * ((float)i / 3 - 1) + cosf(a) * 0.25f, pz = mz + az * ((float)i / 3 - 1) + sinf(a) * 0.25f;
      float s = i == 0 ? 0.62f : 0.42f + 0.06f * sinf((float)i * 2.1f + t);
      t3_mesh *m = V.puffs[i];
      m->base.visible = true;
      t3_object_set_position(m, px, y + 0.55f + 0.08f * sinf(t * 1.3f + (float)i), pz);
      t3_object_set_scale(m, s, s * 0.78f, s);
    }
    break;
  }
  case RF_EMBER: {
    float x = cell_x((float)p->cx[0]), z = cell_x((float)p->cz[0]);
    V.ember->base.visible = true;
    float s = 0.32f + 0.02f * sinf(t * 9);
    t3_object_set_position(V.ember, x, y + 0.35f, z);
    t3_object_set_scale(V.ember, s, s, s);
    V.ember_halo->base.visible = true;
    t3_object_set_position(V.ember_halo, x, y + 0.35f, z);
    t3_object_set_scale(V.ember_halo, s * 1.9f, s * 1.9f, s * 1.9f);
    if (frand() < 0.5f) spark(x + (frand() - 0.5f) * 0.3f, y + 0.35f, z + (frand() - 0.5f) * 0.3f, 1.0f, 0.5f, 0.15f, 0.8f);
    t3_object_set_position(V.ember_light, x, y + 0.5f, z);
    ((t3_light *)V.ember_light)->intensity = 6.0f;
    break;
  }
  case RF_BREAKER: {
    float x = cell_x((float)p->cx[0]), z = cell_x((float)p->cz[0]);
    V.breaker->base.visible = V.breaker_band->base.visible = true;
    t3_object_set_position(V.breaker, x, y + 0.36f, z);
    t3_object_set_scale(V.breaker, 0.33f, 0.33f, 0.33f);
    t3_object_set_position(V.breaker_band, x, y + 0.36f, z);
    t3_object_set_rotation(V.breaker_band, PI * 0.5f, 0, t * 1.5f);
    V.band_mat->emissive_intensity = 1.2f + 0.8f * (0.5f + 0.5f * sinf(t * 3));
    break;
  }
  case RF_FROST: {
    float x = cell_x((float)p->cx[0]), z = cell_x((float)p->cz[0]);
    V.frost->base.visible = true;
    t3_object_set_position(V.frost, x, y + 0.45f, z);
    t3_object_set_rotation(V.frost, 0, t * 0.8f, 0);
    t3_object_set_scale(V.frost, 0.8f, 1.2f, 0.8f);
    break;
  }
  default: break;
  }
  /* the footprint's colour: the piece's own */
  static const float fc[RF_KIND_COUNT][3] = { { 1.0f, 0.62f, 0.25f }, { 0.65f, 0.45f, 1.0f }, { 0.35f, 0.75f, 1.0f },
                                              { 1.0f, 0.42f, 0.12f }, { 1.0f, 0.22f, 0.15f }, { 0.6f, 0.9f, 1.0f } };
  V.foot_mat->color = rgb(fc[p->kind][0], fc[p->kind][1], fc[p->kind][2]);
  V.foot_mat->opacity = 0.42f + 0.16f * sinf(t * 2.6f);
  V.column_mat->color = V.foot_mat->color;
}

/* ── effects ─────────────────────────────────────────────────────────── */
static t3_instanced_mesh *instanced(t3_geometry *geo, int count, int blending, float opacity, const char *name) {
  t3_material *m = t3_mesh_basic_material_new(0xffffff);
  m->transparent = true, m->depth_write = false, m->blending = blending, m->opacity = opacity;
  t3_instanced_mesh *im = t3_instanced_mesh_new(geo, m, count);
  t3_release(m);
  im->mesh.base.cast_shadow = false, im->mesh.base.frustum_culled = false;
  for (int i = 0; i < count; i++) t3_instanced_mesh_set_color_at(im, i, rgb(0, 0, 0));
  im->count = 0;
  cw_node n = cw_node_new("Node3D", name);
  cw_node_add_child(V.root, n);
  t3_object_add(cw_node3d_object(n), im);
  t3_release(im);
  return im;
}

static void set_inst(t3_instanced_mesh *im, int i, float x, float y, float z, float sx, float sy, float sz, float ry, t3_color c) {
  t3_mat4 m;
  t3_quat q = t3_quat_from_euler((t3_euler){ 0, ry, 0, 0 });
  t3_mat4_compose(&m, (t3_vec3){ x, y, z }, q, (t3_vec3){ sx, sy, sz });
  t3_instanced_mesh_set_matrix_at(im, i, &m);
  t3_instanced_mesh_set_color_at(im, i, c);
}

/* a camera-facing soft puff (the steam): a quad turned to the camera, its soft round texture added to the frame */
static void set_billboard(t3_instanced_mesh *im, int i, float x, float y, float z, float size, float spin, t3_color c) {
  float yaw = rf_view_yaw(), pitch = 0.74f;
  t3_quat q = t3_quat_from_euler((t3_euler){ -pitch, yaw, spin, T3_YXZ });
  t3_mat4 m;
  t3_mat4_compose(&m, (t3_vec3){ x, y, z }, q, (t3_vec3){ size, size, size });
  t3_instanced_mesh_set_matrix_at(im, i, &m);
  t3_instanced_mesh_set_color_at(im, i, c);
}
static t3_texture *soft_texture(void) {
  enum { R = 64 };
  uint8_t *px = malloc(R * R * 4);
  for (int y = 0; y < R; y++)
    for (int x = 0; x < R; x++) {
      float dx = ((float)x + 0.5f) / R * 2 - 1, dy = ((float)y + 0.5f) / R * 2 - 1, d = sqrtf(dx * dx + dy * dy);
      float a = d >= 1 ? 0 : (1 - d * d) * (1 - d * d);
      a *= 0.8f + 0.2f * vnoise((float)x * 0.3f, (float)y * 0.3f);
      uint8_t *p = px + (y * R + x) * 4;
      p[0] = p[1] = p[2] = (uint8_t)lroundf(a * 255), p[3] = 255;
    }
  t3_texture *t = t3_data_texture_new(R, R, px);
  free(px);
  t->mag_filter = T3_LINEAR, t->min_filter = T3_LINEAR_MIPMAP_LINEAR, t->generate_mipmaps = true;
  return t;
}

static void puff(float x, float y, float z, float spread) {
  if (V.nsteam >= MAX_STEAM) return;
  particle *p = &V.steam[V.nsteam++];
  *p = (particle){ x + (frand() - 0.5f) * spread, y, z + (frand() - 0.5f) * spread, (frand() - 0.5f) * 0.25f, 0.6f + frand() * 0.9f, (frand() - 0.5f) * 0.25f, 0,
                   2.0f + frand() * 1.6f, 0.25f + frand() * 0.25f, 0.95f, 0.93f, 0.9f };
}
static void spark(float x, float y, float z, float r, float gc, float b, float speed) {
  if (V.nspark >= MAX_SPARK) return;
  particle *p = &V.spark[V.nspark++];
  float a = frand() * 2 * PI, up = 0.5f + frand();
  *p = (particle){ x, y, z, cosf(a) * speed * frand(), up * speed, sinf(a) * speed * frand(), 0, 0.5f + frand() * 0.6f, 0.05f + frand() * 0.05f, r, gc, b };
}
static void add_ring(float x, float y, float z, float size) {
  if (V.nring >= MAX_RINGS) memmove(V.ring, V.ring + 1, sizeof(particle) * (MAX_RINGS - 1)), V.nring--;
  V.ring[V.nring++] = (particle){ x, y, z, 0, 0, 0, 0, 0.9f, size, 0.7f, 0.85f, 1.0f };
}
static void add_rain(float x, float z, float y_land) {
  if (V.nrain >= MAX_RAIN) return;
  V.rain[V.nrain++] = (particle){ x, y_land + 9, z, 0, -14, 0, 0, 9.0f / 14.0f, 1, 0.6f, 0.75f, 0.95f };
}

void rf_view_events(const rf_game *g) {
  for (int i = 0; i < g->nev; i++) {
    const rf_event *e = &g->ev[i];
    float x = cell_x((float)e->x), z = cell_x((float)e->z);
    float y = rf_surface(g, e->x < N ? e->x : 0, e->z < N ? e->z : 0) * RF_UNIT;
    switch (e->kind) {
    case RF_EV_BOIL:
      /* steam over every cell the lake had (the view's water still shows it, going down) */
      for (int zz = 0; zz < N; zz++)
        for (int xx = 0; xx < N; xx++)
          if (V.wd[zz][xx] > 0.03f && g->w[zz][xx] < 0.01f) {
            int k = 2 + (int)fminf(4, V.wd[zz][xx] * 3);
            for (int q = 0; q < k; q++) puff(cell_x((float)xx), (rf_ground(g, xx, zz) + V.wd[zz][xx]) * RF_UNIT, cell_x((float)zz), 0.9f);
          }
      for (int q = 0; q < 40; q++) spark(x, y + 0.2f, z, 1.0f, 0.55f, 0.2f, 3.0f);
      break;
    case RF_EV_SCORCH:
      for (int q = 0; q < 50; q++) spark(x, y + 0.1f, z, 1.0f, 0.5f, 0.15f, 3.5f);
      for (int q = 0; q < 8; q++) puff(x, y, z, 0.6f);
      break;
    case RF_EV_BREAK:
      for (int q = 0; q < 60; q++) spark(x, y + 0.1f, z, 0.85f, 0.25f, 0.15f, 4.5f);
      break;
    case RF_EV_FREEZE:
      for (int q = 0; q < 40; q++) spark(x, y + 0.2f, z, 0.6f, 0.9f, 1.0f, 2.0f);
      break;
    case RF_EV_CLOUD:
      for (int q = 0; q < 6; q++) add_ring(x + (frand() - 0.5f) * 1.5f, y + 0.02f, z + (frand() - 0.5f) * 1.5f, 0.6f + frand() * 0.6f);
      break;
    case RF_EV_RAISE: case RF_EV_CARVE: case RF_EV_REPAIR:
      for (int q = 0; q < 16; q++) spark(x, y, z, 0.7f, 0.65f, 0.55f, 1.6f);
      break;
    case RF_EV_CALM:
      for (int zz = 0; zz < N; zz += 2)
        for (int xx = 0; xx < N; xx += 2) puff(cell_x((float)xx), 0.1f, cell_x((float)zz), 1.6f);
      break;
    default: break;
    }
  }
}

static void step_effects(const rf_game *g, float dt, bool playing) {
  /* ambient rain when the rules rain (the drops that land are the rules' own: one streak a drop, roughly) */
  if (playing && g->tick >= g->rain_on_at && g->state == RF_PLAY) {
    float rate = 60.0f / fmaxf(10, (float)(30 - 2 * g->level));
    static float acc;
    acc += rate * dt;
    while (acc >= 1) {
      acc -= 1;
      float x = (frand() - 0.5f) * N, z = (frand() - 0.5f) * N;
      int cx = (int)(x + HALF), cz = (int)(z + HALF);
      cx = cx < 0 ? 0 : cx >= N ? N - 1 : cx, cz = cz < 0 ? 0 : cz >= N ? N - 1 : cz;
      add_rain(x, z, rf_surface(g, cx, cz) * RF_UNIT);
    }
  }
  for (int i = 0; i < V.nrain;) {
    particle *p = &V.rain[i];
    p->t += dt, p->y += p->vy * dt;
    if (p->t >= p->life) {
      add_ring(p->x, p->y + 0.02f, p->z, 0.35f);
      V.rain[i] = V.rain[--V.nrain];
      continue;
    }
    i++;
  }
  for (int i = 0; i < V.nsteam;) {
    particle *p = &V.steam[i];
    p->t += dt, p->x += p->vx * dt, p->y += p->vy * dt, p->z += p->vz * dt;
    p->vy *= 1 - 0.4f * dt;
    if (p->t >= p->life) { V.steam[i] = V.steam[--V.nsteam]; continue; }
    i++;
  }
  for (int i = 0; i < V.nspark;) {
    particle *p = &V.spark[i];
    p->t += dt, p->x += p->vx * dt, p->y += p->vy * dt, p->z += p->vz * dt;
    p->vy -= 6 * dt;
    if (p->t >= p->life) { V.spark[i] = V.spark[--V.nspark]; continue; }
    i++;
  }
  for (int i = 0; i < V.nring;) {
    particle *p = &V.ring[i];
    p->t += dt;
    if (p->t >= p->life) { memmove(V.ring + i, V.ring + i + 1, sizeof(particle) * (size_t)(V.nring - i - 1)); V.nring--; continue; }
    i++;
  }
  /* draw */
  int k = 0;
  for (int i = 0; i < V.nsteam; i++) {
    particle *p = &V.steam[i];
    float a = p->t / p->life, fade = a < 0.15f ? a / 0.15f : 1 - (a - 0.15f) / 0.85f;
    fade = fade * fade * 0.22f;
    float s = p->size * 2.2f * (1 + a * 1.8f);
    set_billboard(V.steam_im, k++, p->x, p->y, p->z, s, a * 1.5f + p->vx * 4, rgb(p->r * fade, p->gc * fade, p->b * fade));
  }
  V.steam_im->count = k;
  V.steam_im->instance_matrix->version++;
  if (V.steam_im->instance_color) V.steam_im->instance_color->version++;
  k = 0;
  for (int i = 0; i < V.nrain; i++) {
    particle *p = &V.rain[i];
    set_inst(V.rain_im, k++, p->x, p->y + 0.35f, p->z, 1.6f, 1.2f, 1.6f, 0, rgb(0.55f, 0.65f, 0.80f));
  }
  V.rain_im->count = k;
  V.rain_im->instance_matrix->version++;
  if (V.rain_im->instance_color) V.rain_im->instance_color->version++;
  k = 0;
  for (int i = 0; i < V.nring; i++) {
    particle *p = &V.ring[i];
    float a = p->t / p->life, s = p->size * (0.2f + a), f = (1 - a) * (1 - a) * 0.5f;
    set_inst(V.ring_im, k++, p->x, p->y, p->z, s, 1, s, 0, rgb(p->r * f, p->gc * f, p->b * f));
  }
  V.ring_im->count = k;
  V.ring_im->instance_matrix->version++;
  if (V.ring_im->instance_color) V.ring_im->instance_color->version++;
  k = 0;
  for (int i = 0; i < V.nspark; i++) {
    particle *p = &V.spark[i];
    float a = 1 - p->t / p->life;
    set_inst(V.spark_im, k++, p->x, p->y, p->z, p->size, p->size, p->size, 0, rgb(p->r * a * 2, p->gc * a * 2, p->b * a * 2));
  }
  V.spark_im->count = k;
  V.spark_im->instance_matrix->version++;
  if (V.spark_im->instance_color) V.spark_im->instance_color->version++;
  /* leaks: a stream over the rim at each leaking edge cell, a ring of light on the cell; a hole's stream drops
   * through the rock */
  k = 0;
  int kr = 0;
  for (int z = 0; z < N && k < MAX_STREAM; z++)
    for (int x = 0; x < N && k < MAX_STREAM; x++) {
      float l = g->leak_glow[z][x];
      if (l < 0.004f) continue;
      float amt = fminf(1, l * 30);
      float top = rf_surface(g, x, z) * RF_UNIT;
      float cx = cell_x((float)x), cz = cell_x((float)z);
      t3_color c = rgb(0.35f * amt + 0.05f, 0.6f * amt + 0.08f, 0.9f * amt + 0.1f);
      if (g->hole[z][x]) {
        set_inst(V.stream_im, k++, cx, -1.2f, cz, 0.25f + 0.3f * amt, 3.0f, 0.25f + 0.3f * amt, V.time, c);
      } else {
        /* which rim it pours over: each open side of an edge cell */
        int sides[4][2] = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } };
        for (int s = 0; s < 4 && k < MAX_STREAM; s++) {
          int nx = x + sides[s][0], nz = z + sides[s][1];
          if (nx >= 0 && nz >= 0 && nx < N && nz < N) continue;
          float ex = cx + (float)sides[s][0] * 0.55f, ez = cz + (float)sides[s][1] * 0.55f;
          float len = 2.2f + 1.5f * amt;
          float wdt = 0.12f + 0.3f * amt;
          set_inst(V.stream_im, k++, ex, top - len * 0.5f, ez, sides[s][0] ? 0.06f : wdt, len, sides[s][1] ? 0.06f : wdt, 0, c);
        }
      }
      if (kr < MAX_STREAM && amt > 0.15f) {
        float pulse = 0.6f + 0.4f * sinf(V.time * 3.0f + (float)(x + z));
        float f = amt * pulse;
        set_inst(V.leakring_im, kr++, cx, top + 0.04f, cz, 0.42f, 1, 0.42f, 0, rgb(0.25f * f, 0.75f * f, 1.0f * f));
      }
    }
  V.nstream = k;
  V.stream_im->count = k;
  V.stream_im->instance_matrix->version++;
  if (V.stream_im->instance_color) V.stream_im->instance_color->version++;
  V.leakring_im->count = kr;
  V.leakring_im->instance_matrix->version++;
  if (V.leakring_im->instance_color) V.leakring_im->instance_color->version++;
}

/* ── moonlilies and the veil ───────────────────────────────────────────── */
static void build_lilies(void) {
  t3_material *petal = standard(rgb(0.95f, 0.80f, 0.88f), 0.6f, 0, rgb(1.0f, 0.55f, 0.75f), 1.6f);
  t3_material *pad = standard(rgb(0.12f, 0.30f, 0.14f), 0.7f, 0, rgb(0, 0, 0), 0);
  t3_material *heart = standard(rgb(1.0f, 0.9f, 0.5f), 0.4f, 0, rgb(1.0f, 0.85f, 0.4f), 2.5f);
  t3_geometry *ball = t3_sphere_geometry_new(1, 16, 10);
  t3_geometry *disc = t3_cylinder_geometry_new(0.42f, 0.42f, 0.02f, 24, 1, false);
  cw_node n = cw_node_new("Node3D", "Lilies");
  cw_node_add_child(V.root, n);
  for (int i = 0; i < MAX_LILY; i++) {
    t3_object *grp = t3_group_new();
    t3_object_add(cw_node3d_object(n), grp);
    t3_release(grp);
    add_mesh((t3_object *)grp, disc, pad, false);
    for (int p = 0; p < 6; p++) {
      float a = (float)p / 6 * 2 * PI;
      t3_mesh *m = add_mesh((t3_object *)grp, ball, petal, false);
      t3_object_set_position(m, cosf(a) * 0.13f, 0.08f, sinf(a) * 0.13f);
      t3_object_set_rotation(m, sinf(a) * 0.6f, -a, cosf(a) * 0.6f);
      t3_object_set_scale(m, 0.16f, 0.05f, 0.07f);
    }
    t3_mesh *h = add_mesh((t3_object *)grp, ball, heart, false);
    t3_object_set_position(h, 0, 0.1f, 0);
    t3_object_set_scale(h, 0.06f, 0.06f, 0.06f);
    grp->visible = false;
    V.lily[i] = grp;
  }
  t3_release(petal), t3_release(pad), t3_release(heart), t3_release(ball), t3_release(disc);
}

static void frame_lilies(const rf_game *g, float dt) {
  int shown = 0;
  for (int i = 0; i < g->nlake && shown < MAX_LILY; i++) {
    const rf_lake *L = &g->lake[i];
    if (!L->lily) continue;
    int k = shown++;
    /* the lily sits on the lake's deepest water near its middle */
    float tx = cell_x(L->cx), tz = cell_x(L->cz);
    if (V.lily_a[k] <= 0.01f) V.lily_x[k] = tx, V.lily_z[k] = tz;
    V.lily_x[k] += (tx - V.lily_x[k]) * fminf(1, dt * 0.8f), V.lily_z[k] += (tz - V.lily_z[k]) * fminf(1, dt * 0.8f);
    V.lily_a[k] = fminf(1, V.lily_a[k] + dt * 0.8f);
  }
  for (int k = shown; k < MAX_LILY; k++) V.lily_a[k] = fmaxf(0, V.lily_a[k] - dt * 1.5f);
  for (int k = 0; k < MAX_LILY; k++) {
    t3_object *grp = V.lily[k];
    float a = V.lily_a[k];
    grp->visible = a > 0.01f;
    if (!grp->visible) continue;
    int cx = (int)floorf(V.lily_x[k] + HALF), cz = (int)floorf(V.lily_z[k] + HALF);
    cx = cx < 0 ? 0 : cx >= N ? N - 1 : cx, cz = cz < 0 ? 0 : cz >= N ? N - 1 : cz;
    float y = (rf_ground(g, cx, cz) + V.wd[cz][cx]) * RF_UNIT + 0.005f;
    float s = a * a * (3 - 2 * a) * 2.6f;
    t3_object_set_position(grp, V.lily_x[k] + 0.08f * sinf(V.time * 0.4f + (float)k), y + 0.015f * sinf(V.time * 1.3f + (float)k), V.lily_z[k] + 0.08f * cosf(V.time * 0.33f + (float)k));
    t3_object_set_rotation(grp, 0, V.time * 0.12f + (float)k, 0);
    t3_object_set_scale(grp, s, s, s);
  }
}

static void build_veil(void) {
  enum { U = 64, W = 6 };
  t3_geometry *geo = t3_geometry_new();
  float zero[U * W * 3] = { 0 };
  t3_geometry_set_attribute(geo, T3_ATTR_POSITION, t3_attribute_new(T3_FLOAT32, zero, U * W, 3));
  t3_geometry_set_attribute(geo, T3_ATTR_COLOR, t3_attribute_new(T3_FLOAT32, zero, U * W, 3));
  uint16_t idx[(U - 1) * (W - 1) * 6];
  int n = 0;
  for (int w = 0; w + 1 < W; w++)
    for (int u = 0; u + 1 < U; u++) {
      uint16_t v0 = (uint16_t)(w * U + u), v1 = (uint16_t)(v0 + 1), v2 = (uint16_t)(v0 + U), v3 = (uint16_t)(v2 + 1);
      idx[n++] = v0, idx[n++] = v2, idx[n++] = v1, idx[n++] = v1, idx[n++] = v2, idx[n++] = v3;
    }
  t3_geometry_set_index(geo, t3_attribute_new(T3_UINT16, idx, n, 1));
  t3_material *m = t3_mesh_basic_material_new(0xffffff);
  m->vertex_colors = true, m->transparent = true, m->depth_write = false, m->blending = 2, m->side = T3_DOUBLE_SIDE;
  V.veil = t3_mesh_new(geo, m);
  V.veil->base.frustum_culled = false;
  V.veil_geo = geo;
  cw_node node = cw_node_new("Node3D", "Veil");
  cw_node_add_child(V.root, node);
  t3_object_add(cw_node3d_object(node), V.veil);
  t3_release(V.veil), t3_release(m), t3_release(geo);
}

static void frame_veil(const rf_game *g, float dt) {
  enum { U = 64, W = 6 };
  float goal = g->aurora ? 1 : 0;
  V.veil_a += (goal - V.veil_a) * fminf(1, dt * 0.7f);
  V.veil->base.visible = V.veil_a > 0.01f;
  if (!V.veil->base.visible) return;
  float *pos = t3_attribute_f32(V.veil_geo->attributes[T3_ATTR_POSITION]);
  float *col = t3_attribute_f32(V.veil_geo->attributes[T3_ATTR_COLOR]);
  float t = V.time;
  for (int w = 0; w < W; w++)
    for (int u = 0; u < U; u++) {
      float s = (float)u / (U - 1), v = (float)w / (W - 1);
      /* an arc of curtain behind and over the island, rippling slowly */
      float ang = V.yaw + 0.42f + (s - 0.5f) * 2.4f;
      float r = 11.5f + 1.2f * sinf(s * 7 + t * 0.35f);
      float *p = pos + (w * U + u) * 3;
      p[0] = sinf(ang) * r * -1, p[2] = cosf(ang) * r * -1;
      p[1] = 3.5f + v * 4.5f + 0.6f * sinf(s * 5 - t * 0.5f);
      float edge = sinf(s * PI) * (1 - v) * sinf(v * PI + 0.2f);
      float a = V.veil_a * edge * (0.6f + 0.4f * sinf(s * 13 + t * 0.7f));
      float *c = col + (w * U + u) * 3;
      c[0] = (0.25f + 0.5f * v) * a * 0.5f, c[1] = (0.9f - 0.5f * v) * a * 0.55f, c[2] = (0.55f + 0.4f * v) * a * 0.6f;
    }
  V.veil_geo->attributes[T3_ATTR_POSITION]->version++;
  V.veil_geo->attributes[T3_ATTR_COLOR]->version++;
}

/* ── the camera ──────────────────────────────────────────────────────── */
static void frame_camera(float dt, int quarter) {
  V.yaw_goal = (float)quarter * PI * 0.5f;
  float d = V.yaw_goal - V.yaw;
  V.yaw += d * fminf(1, dt * 6);
  float yaw = V.yaw + 0.42f, pitch = 0.74f, dist = 30.0f;
  V.at[0] = 0, V.at[1] = -0.9f, V.at[2] = 0;
  V.eye[0] = V.at[0] + sinf(yaw) * cosf(pitch) * dist;
  V.eye[1] = V.at[1] + sinf(pitch) * dist;
  V.eye[2] = V.at[2] + cosf(yaw) * cosf(pitch) * dist;
  cw_node3d_set_position(V.cam, (t3_vec3){ V.eye[0], V.eye[1], V.eye[2] });
  cw_node3d_look_at(V.cam, (t3_vec3){ V.at[0], V.at[1], V.at[2] }, (t3_vec3){ 0, 1, 0 });
}

float rf_view_yaw(void) { return V.yaw + 0.42f; }

bool rf_view_project(float x, float y, float z, float *sx, float *sy) {
  /* the camera's basis */
  float f[3] = { V.at[0] - V.eye[0], V.at[1] - V.eye[1], V.at[2] - V.eye[2] };
  float fl = sqrtf(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
  f[0] /= fl, f[1] /= fl, f[2] /= fl;
  float r[3] = { -f[2], 0, f[0] }, rl = sqrtf(r[0] * r[0] + r[2] * r[2]);
  r[0] /= rl, r[2] /= rl;
  float u[3] = { r[1] * f[2] - r[2] * f[1], r[2] * f[0] - r[0] * f[2], r[0] * f[1] - r[1] * f[0] };
  float d[3] = { x - V.eye[0], y - V.eye[1], z - V.eye[2] };
  float cz = d[0] * f[0] + d[1] * f[1] + d[2] * f[2];
  if (cz < 0.1f) return false;
  float cx = d[0] * r[0] + d[1] * r[1] + d[2] * r[2], cy = d[0] * u[0] + d[1] * u[1] + d[2] * u[2];
  float th = tanf(34.0f * PI / 180 * 0.5f);
  *sx = 960 + cx / (cz * th * (16.0f / 9)) * 960;
  *sy = 540 - cy / (cz * th) * 540;
  return true;
}

/* ── the dome: the dusk sky round the island and the sea of cloud far under it ── */
static float smooth01(float a, float b, float x) { float t = (x - a) / (b - a); t = t < 0 ? 0 : t > 1 ? 1 : t; return t * t * (3 - 2 * t); }
static void build_dome(void) {
  enum { AZ = 128, EL = 160 };
  int nv = (AZ + 1) * (EL + 1);
  float *pos = malloc(sizeof(float) * 3 * (size_t)nv), *col = malloc(sizeof(float) * 3 * (size_t)nv);
  /* the warm side: where the camera first looks (the sun is low behind the island) */
  float gx = -sinf(0.42f), gz = -cosf(0.42f);
  for (int e = 0; e <= EL; e++)
    for (int a = 0; a <= AZ; a++) {
      float th = (float)a / AZ * 2 * PI, el = -PI * 0.5f + (float)e / EL * PI;
      float dx = cosf(el) * cosf(th), dy = sinf(el), dz = cosf(el) * sinf(th);
      float *p = pos + (e * (AZ + 1) + a) * 3;
      p[0] = dx * 400, p[1] = dy * 400 - 20, p[2] = dz * 400;
      float warm = fmaxf(0, dx * gx + dz * gz);
      warm = powf(warm, 3);
      /* above: indigo to violet to amber at the horizon */
      float up = smooth01(0.0f, 0.55f, dy);
      float c[3];
      float hz[3] = { 0.55f + 0.9f * warm, 0.30f + 0.38f * warm, 0.30f + 0.08f * warm };
      float mid[3] = { 0.20f, 0.14f, 0.34f }, top[3] = { 0.035f, 0.04f, 0.12f };
      float k = smooth01(0.0f, 0.18f, dy), k2 = smooth01(0.15f, 0.7f, dy);
      for (int q = 0; q < 3; q++) c[q] = hz[q] + (mid[q] - hz[q]) * k, c[q] = c[q] + (top[q] - c[q]) * k2;
      (void)up;
      /* below: the cloud sea, lit lilac near the horizon, deep blue far down, soft bands of cloud */
      if (dy < 0) {
        float d = smooth01(0.0f, 0.5f, -dy);
        float band = 0.85f + 0.3f * vnoise(th * 9.0f, -dy * 14.0f) * vnoise(th * 3.0f + 4, -dy * 5.0f);
        float sea[3] = { (0.42f + 0.6f * warm) * band, (0.30f + 0.25f * warm) * band, (0.42f + 0.05f * warm) * band };
        float deep[3] = { 0.05f, 0.05f, 0.12f };
        float hzc[3] = { hz[0], hz[1], hz[2] };
        float k3 = smooth01(0.0f, 0.04f, -dy);
        for (int q = 0; q < 3; q++) {
          float s = sea[q] + (deep[q] - sea[q]) * d;
          c[q] = hzc[q] + (s - hzc[q]) * k3;
        }
      }
      float *o = col + (e * (AZ + 1) + a) * 3;
      o[0] = c[0], o[1] = c[1], o[2] = c[2];
    }
  int ni = AZ * EL * 6;
  uint32_t *idx = malloc(sizeof(uint32_t) * (size_t)ni);
  int n = 0;
  for (int e = 0; e < EL; e++)
    for (int a = 0; a < AZ; a++) {
      uint32_t v0 = (uint32_t)(e * (AZ + 1) + a), v1 = v0 + 1, v2 = v0 + AZ + 1, v3 = v2 + 1;
      idx[n++] = v0, idx[n++] = v1, idx[n++] = v2, idx[n++] = v1, idx[n++] = v3, idx[n++] = v2;
    }
  t3_geometry *geo = t3_geometry_new();
  t3_geometry_set_attribute(geo, T3_ATTR_POSITION, t3_attribute_new(T3_FLOAT32, pos, nv, 3));
  t3_geometry_set_attribute(geo, T3_ATTR_COLOR, t3_attribute_new(T3_FLOAT32, col, nv, 3));
  t3_geometry_set_index(geo, t3_attribute_new(T3_UINT32, idx, n, 1));
  free(pos), free(col), free(idx);
  t3_material *m = t3_mesh_basic_material_new(0xffffff);
  m->vertex_colors = true, m->side = T3_DOUBLE_SIDE, m->depth_write = false, m->fog = false;
  t3_mesh *mesh = t3_mesh_new(geo, m);
  mesh->base.cast_shadow = mesh->base.receive_shadow = false, mesh->base.render_order = -100, mesh->base.frustum_culled = false;
  cw_node node = cw_node_new("Node3D", "Dome");
  cw_node_add_child(V.root, node);
  t3_object_add(cw_node3d_object(node), mesh);
  t3_release(mesh), t3_release(m), t3_release(geo);
}

/* ── the frame ───────────────────────────────────────────────────────── */
void rf_view_reset(void) {
  memset(V.wd, 0, sizeof V.wd), memset(V.glow, 0, sizeof V.glow);
  V.nsteam = V.nrain = V.nring = V.nspark = 0;
  V.land_version = -1;
}

void rf_view_frame(const rf_game *g, float alpha, float dt, int cam_quarter, bool playing) {
  V.time += dt;
  /* the shown water eases toward the rules' (rises quickly, drains over a second or so) */
  for (int z = 0; z < N; z++)
    for (int x = 0; x < N; x++) {
      float w = g->w[z][x] + g->ice[z][x], d = w - V.wd[z][x];
      V.wd[z][x] += d * fminf(1, dt * (d > 0 ? 10.0f : 2.2f));
      float goal = g->warn_cells[z][x] ? 1.0f : 0;
      V.glow[z][x] += (goal - V.glow[z][x]) * fminf(1, dt * 2.5f);
    }
  if (g->land_version != V.land_version) {
    V.land_version = g->land_version;
    build_land(g);
  }
  colour_land(g);
  build_water(g);
  /* ice: the water turns pale and rough while it is frozen */
  bool frozen = g->frost_t > 0;
  if (!V.water_tuned) {
  V.water_mat->roughness = frozen ? 0.35f : 0.03f;
  V.water_mat->transmission = frozen ? 0.55f : 1.0f;
  static int was_frozen = -1;
  if (was_frozen != (int)frozen) {
    was_frozen = frozen;
    const float sh[4] = { 0.80f, 0.97f, 0.95f, 1 }, dp[4] = { 0.06f, 0.30f, 0.36f, 1 }, ish[4] = { 0.85f, 0.93f, 1.0f, 1 }, idp[4] = { 0.55f, 0.72f, 0.85f, 1 };
    cw_surface_set(V.water_mat, "rfwater", "shallow", frozen ? ish : sh, 4);
    cw_surface_set(V.water_mat, "rfwater", "deep", frozen ? idp : dp, 4);
  }
  }
  build_foot(g, playing && g->state == RF_PLAY);
  frame_piece(g, alpha, playing);
  step_effects(g, dt, playing);
  frame_lilies(g, dt);
  frame_veil(g, dt);
  frame_camera(dt, cam_quarter);
}

void rf_view_water(float transmission, float rough, float att_dist, float thick, float nscale, float r, float g, float b) {
  V.water_mat->transmission = transmission, V.water_mat->roughness = rough, V.water_mat->attenuation_distance = att_dist;
  V.water_mat->thickness = thick, V.water_mat->normal_scale = (t3_vec2){ nscale, nscale };
  V.water_mat->attenuation_color = rgb(r, g, b);
  V.water_tuned = true;
}
void rf_view_counts(int *steam, int *rain, int *streams) { *steam = V.nsteam, *rain = V.nrain, *streams = V.nstream; }

void rf_view_init(cw_node root) {
  memset(&V, 0, sizeof V);
  V.rng = 12345;
  V.root = root;
  V.land_version = -1;
  V.cam = cw_node_get(root, "Main/Camera");
  /* the land */
  V.land_geo = grid_geometry(true, true);
  V.land_mat = t3_mesh_standard_material_new(0xffffff);
  V.land_mat->vertex_colors = true, V.land_mat->roughness = 0.92f;
  {
    t3_texture *gt = grain_texture();
    t3_material_set_map(V.land_mat, gt);
    t3_release(gt);
  }
  V.land = t3_mesh_new(V.land_geo, V.land_mat);
  proc_node("Land", V.land, true);
  t3_release(V.land);
  V.rock_mat = t3_mesh_standard_material_new(0xffffff);
  V.rock_mat->vertex_colors = true, V.rock_mat->roughness = 0.95f;
  build_rock();
  /* the water */
  V.water_geo = grid_geometry(false, true);
  {
    float *zero = calloc((size_t)G * G, sizeof(float));
    t3_geometry_set_named_attribute(V.water_geo, "depth", t3_attribute_new(T3_FLOAT32, zero, G * G, 1));
    free(zero);
    static const cw_surface_param wp[] = {
      { "shallow", CW_SURFACE_COLOR, .value = { 0.80f, 0.97f, 0.95f, 1 } },
      { "deep", CW_SURFACE_COLOR, .value = { 0.06f, 0.30f, 0.36f, 1 } },
      { "foam", CW_SURFACE_COLOR, .value = { 0.10f, 0.12f, 0.13f, 0.06f } },
    };
    cw_surface_register(&(cw_surface_desc){ .name = "rfwater", .params = wp, .param_count = 3 });
  }
  V.water_mat = t3_mesh_physical_material_new(0xffffff);
  V.water_mat->roughness = 0.03f, V.water_mat->metalness = 0;
  V.water_mat->transmission = 1.0f, V.water_mat->ior = 1.333f, V.water_mat->thickness = 0.5f;
  V.water_mat->attenuation_color = rgb(0.55f, 0.85f, 0.85f), V.water_mat->attenuation_distance = 2.5f;
  V.water_mat->specular_intensity = 1.0f;
  V.ripples = ripple_texture();
  t3_material_set_texture(V.water_mat, T3_NORMAL_MAP, V.ripples);
  V.water_mat->normal_scale = (t3_vec2){ 0.8f, 0.8f };
  cw_surface_apply(V.water_mat, "rfwater");
  V.water = t3_mesh_new(V.water_geo, V.water_mat);
  V.water->base.cast_shadow = false, V.water->base.receive_shadow = true;
  V.water->base.frustum_culled = false;
  proc_node("Water", V.water, false);
  t3_release(V.water);
  /* the footprint */
  V.foot_geo = foot_geometry();
  V.foot_mat = t3_mesh_basic_material_new(0xffa040);
  V.foot_mat->transparent = true, V.foot_mat->depth_write = false, V.foot_mat->opacity = 0.5f;
  V.foot = t3_mesh_new(V.foot_geo, V.foot_mat);
  V.foot->base.cast_shadow = false, V.foot->base.receive_shadow = false, V.foot->base.render_order = 2;
  V.foot->base.frustum_culled = false;
  cw_node fn = cw_node_new("Node3D", "Footprint");
  cw_node_add_child(V.root, fn);
  t3_object_add(cw_node3d_object(fn), V.foot);
  t3_release(V.foot);
  build_pieces();
  /* effects */
  t3_geometry *puffg = t3_icosahedron_geometry_new(1, 1);
  {
    t3_geometry *quad = t3_plane_geometry_new(1, 1, 1, 1);
    V.steam_im = instanced(quad, MAX_STEAM, 2, 1, "Steam");
    t3_texture *soft = soft_texture();
    t3_material_set_map(V.steam_im->mesh.materials[0], soft);
    t3_release(soft), t3_release(quad);
  }
  V.spark_im = instanced(puffg, MAX_SPARK, 2, 1, "Sparks");
  t3_release(puffg);
  t3_geometry *streak = t3_box_geometry_new(0.025f, 0.7f, 0.025f, 1, 1, 1);
  V.rain_im = instanced(streak, MAX_RAIN, 2, 1, "Rain");
  t3_release(streak);
  t3_geometry *ringg = t3_ring_geometry_new(0.8f, 1.0f, 28, 1);
  t3_geometry_rotate_x(ringg, -PI * 0.5f);
  V.ring_im = instanced(ringg, MAX_RINGS, 2, 1, "Rings");
  V.leakring_im = instanced(ringg, MAX_STREAM, 2, 1, "LeakRings");
  t3_release(ringg);
  t3_geometry *sheet = t3_box_geometry_new(1, 1, 1, 1, 1, 1);
  V.stream_im = instanced(sheet, MAX_STREAM, 2, 1, "Streams");
  t3_release(sheet);
  build_lilies();
  build_veil();
  build_dome();
}
