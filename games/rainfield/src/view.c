/* rainfield's 3D view (view.h).
 *
 *   the land     one heightfield mesh over the plot, S x S quads a cell: each cell a terrace of its height, its edges
 *                sloping into its neighbours'; drawn by shaders/rfland.mjs (moss on the flats, rock in strata on the
 *                faces); a band a height unit so heights read; wet ground darker, with caustics; a hole a shaft into the
 *                rock; the cells a coming tremor will lower glowing ember red, swelling and fading
 *   the rock     the plot's cliffs (rebuilt with the rim's heights) and the crag hanging under it, made once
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
#include "cartwheel/environment.h"
#include "cartwheel/scene_file.h"

#define N RF_N
#define S 8                 /* subdivisions a cell */
#define G (N * S + 1)       /* grid vertices a side */
#define HALF (N * 0.5f)
#define MAX_STEAM 320
#define MAX_RAIN 260
#define MAX_RINGS 64
#define MAX_SPARK 160
#define MAX_STREAM 128
#define MAX_LILY 6
#define PI 3.14159265f

static float cell_x(float x) { return x - HALF + 0.5f; }
static void spark(float x, float y, float z, float r, float gc, float b, float speed);
static void build_skirt(void);
static void add_rain_from(float x, float z, float y_top, float y_land);

typedef struct { float x, y, z, vx, vy, vz, t, life, size, r, gc, b; } particle;

static struct {
  cw_node root;
  t3_geometry *land_geo, *water_geo, *foot_geo, *skirt_geo;
  t3_mesh *land, *water, *foot, *skirt;
  t3_material *sky_mat;
  t3_texture *noise;
  float sun[4];       /* toward the sun (the sky's), and the time */
  float steam_t[N][N]; /* how long a boiled cell still gives off steam */
  t3_material *land_mat, *water_mat, *foot_mat, *rock_mat;
  int land_version;
  float wd[N][N];     /* the water depth shown (eases toward the rules' water: a boiled lake goes down in steam) */
  float damp[N][N], drift[N][N][2], falls[N][N][4];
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
  m->base.cast_shadow = cast, m->base.receive_shadow = true; /* (the procedural mesh keeps its own flags) */
  cw_mesh3d_set_procedural(n, m);
  return n;
}

static float hash2(int x, int z) {
  uint32_t h = (uint32_t)x * 73856093u ^ (uint32_t)z * 19349663u;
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
  build_skirt();
}

/* the land's shading a vertex: the colour is the surface's (shaders/rfland.mjs, moss on the flats and rock on the
 * faces); the vertex colour multiplies it (terraces a touch lighter the higher they stand, crevices shaded, wet ground
 * darker), and `lw` carries the tremor's glow and the wetness (caustics) */
static void colour_land(const rf_game *g) {
  const float *pos = t3_attribute_f32(V.land_geo->attributes[T3_ATTR_POSITION]);
  float *col = t3_attribute_f32(V.land_geo->attributes[T3_ATTR_COLOR]);
  t3_attribute *la = t3_geometry_get_named_attribute(V.land_geo, "lw");
  float *lw = t3_attribute_f32(la);
  float pulse = 0.5f + 0.5f * sinf(V.time * 2.4f); /* about 0.4 Hz: swells and fades */
  for (int j = 0; j < G; j++)
    for (int i = 0; i < G; i++) {
      int k = j * G + i;
      float y = pos[k * 3 + 1];
      float units = y / RF_UNIT;
      int band = (int)floorf(units + 0.5f);
      float c = 1.0f + 0.06f * (float)(band > 0 ? band : 0) + ((band & 1) ? 0.05f : 0);
      if (y < -0.5f) c = 0.05f; /* a hole's shaft */
      int cx[4], cz[4];
      int nc = vertex_cells(i, j, cx, cz);
      float wet = 0, glow = 0;
      for (int a = 0; a < nc; a++) {
        wet = fmaxf(wet, V.damp[cz[a]][cx[a]]);
        glow = fmaxf(glow, V.glow[cz[a]][cx[a]]);
      }
      /* crevices: a vertex lower than the ground round it (the foot of a wall) is shaded, so terraces read crisp */
      int i0 = i > 2 ? i - 2 : 0, i1 = i < G - 3 ? i + 2 : G - 1, j0 = j > 2 ? j - 2 : 0, j1 = j < G - 3 ? j + 2 : G - 1;
      float around = (pos[(j * G + i0) * 3 + 1] + pos[(j * G + i1) * 3 + 1] + pos[(j0 * G + i) * 3 + 1] + pos[(j1 * G + i) * 3 + 1]) * 0.25f;
      float cav = fminf(1, fmaxf(0, (around - y) * 3.0f));
      float ridge = fminf(1, fmaxf(0, (y - around) * 4.0f));
      c *= (1 - 0.55f * cav) * (1 + 0.18f * ridge);
      float dk = 1 - 0.5f * wet;
      col[k * 3] = c * dk * 0.92f, col[k * 3 + 1] = c * dk * 0.97f, col[k * 3 + 2] = c * dk;
      lw[k * 2] = glow * (0.45f + 0.55f * pulse), lw[k * 2 + 1] = wet;
    }
  V.land_geo->attributes[T3_ATTR_COLOR]->version++;
  la->version++;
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

/* the plot's sides: a cliff from the land's edge down to the top of the hanging rock, rebuilt with the land (the rim's
 * heights change), drawn with the land's surface so the strata run on from the terraces' faces */
#define SKIRT_BOTTOM -1.3f
static t3_geometry *skirt_geometry(void) {
  int nv = 4 * G * 2;
  t3_geometry *geo = t3_geometry_new();
  float *zero = calloc((size_t)nv * 3, sizeof(float));
  t3_geometry_set_attribute(geo, T3_ATTR_POSITION, t3_attribute_new(T3_FLOAT32, zero, nv, 3));
  t3_geometry_set_attribute(geo, T3_ATTR_NORMAL, t3_attribute_new(T3_FLOAT32, zero, nv, 3));
  t3_geometry_set_attribute(geo, T3_ATTR_COLOR, t3_attribute_new(T3_FLOAT32, zero, nv, 3));
  t3_geometry_set_named_attribute(geo, "lw", t3_attribute_new(T3_FLOAT32, zero, nv, 2));
  free(zero);
  uint16_t *idx = malloc(sizeof(uint16_t) * 4 * (G - 1) * 6);
  int n = 0;
  for (int sd = 0; sd < 4; sd++)
    for (int i = 0; i + 1 < G; i++) {
      uint16_t t0 = (uint16_t)((sd * G + i) * 2), t1 = (uint16_t)(t0 + 2), b0 = (uint16_t)(t0 + 1), b1 = (uint16_t)(t0 + 3);
      /* sides 0 and 1 walk so that (top, next top, bottom) faces out; 2 and 3 the other way */
      if (sd == 0 || sd == 1) idx[n++] = t0, idx[n++] = t1, idx[n++] = b0, idx[n++] = t1, idx[n++] = b1, idx[n++] = b0;
      else idx[n++] = t0, idx[n++] = b0, idx[n++] = t1, idx[n++] = t1, idx[n++] = b0, idx[n++] = b1;
    }
  t3_geometry_set_index(geo, t3_attribute_new(T3_UINT16, idx, n, 1));
  free(idx);
  return geo;
}

static void build_skirt(void) {
  const float *lp = t3_attribute_f32(V.land_geo->attributes[T3_ATTR_POSITION]);
  float *pos = t3_attribute_f32(V.skirt_geo->attributes[T3_ATTR_POSITION]);
  float *nor = t3_attribute_f32(V.skirt_geo->attributes[T3_ATTR_NORMAL]);
  float *col = t3_attribute_f32(V.skirt_geo->attributes[T3_ATTR_COLOR]);
  /* side 0: z = -HALF (x walks +), 1: x = +HALF (z walks +), 2: z = +HALF (x walks +), 3: x = -HALF (z walks +) */
  for (int sd = 0; sd < 4; sd++)
    for (int i = 0; i < G; i++) {
      int gi = sd == 0 ? i : sd == 1 ? G - 1 : sd == 2 ? i : 0, gj = sd == 0 ? 0 : sd == 1 ? i : sd == 2 ? G - 1 : i;
      const float *v = lp + (gj * G + gi) * 3;
      float top = fmaxf(v[1], SKIRT_BOTTOM + 0.05f);
      float *t = pos + ((sd * G + i) * 2) * 3, *b = t + 3;
      t[0] = b[0] = v[0], t[2] = b[2] = v[2], t[1] = top;
      /* the foot wanders a little, a broken edge where the cliff meets the hanging rock */
      b[1] = SKIRT_BOTTOM - 0.12f * vnoise((float)i * 0.35f, (float)sd * 7.0f);
      float nx = sd == 1 ? 1.0f : sd == 3 ? -1.0f : 0, nz = sd == 0 ? -1.0f : sd == 2 ? 1.0f : 0;
      float *nt = nor + ((sd * G + i) * 2) * 3;
      nt[0] = nt[3] = nx, nt[1] = nt[4] = 0, nt[2] = nt[5] = nz;
      float *ct = col + ((sd * G + i) * 2) * 3;
      ct[0] = ct[1] = ct[2] = 1.0f, ct[3] = ct[4] = ct[5] = 0.7f;
    }
  V.skirt_geo->attributes[T3_ATTR_POSITION]->version++;
  V.skirt_geo->attributes[T3_ATTR_NORMAL]->version++;
  V.skirt_geo->attributes[T3_ATTR_COLOR]->version++;
  t3_geometry_compute_bounding_sphere(V.skirt_geo);
}

/* the hanging rock under the plot: rings of vertices from the cliff's foot down to a crag far under it, lumpy, with
 * ledges and the long teeth of rock a floating island trails; the land's surface gives it strata, darker as it goes
 * down; the vertex colour its hollows */
static void build_rock(void) {
  enum { AROUND = 160, RINGS = 18 };
  int nv = AROUND * RINGS + 1;
  float *pos = malloc(sizeof(float) * 3 * (size_t)nv), *col = malloc(sizeof(float) * 3 * (size_t)nv);
  float *radv = malloc(sizeof(float) * (size_t)nv);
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
      float ang = (float)a / AROUND * 2 * PI;
      float lump = vnoise(cosf(ang) * 2.2f + 7, sinf(ang) * 2.2f + (float)r * 0.35f) - 0.5f;
      float fine = vnoise(cosf(ang) * 9.0f + 3, sinf(ang) * 9.0f + (float)r * 1.7f) - 0.5f;
      /* teeth: a few long fingers of rock that hang lower than the rest */
      float tooth = powf(fmaxf(0, vnoise(cosf(ang) * 8.0f + 11, sinf(ang) * 8.0f + 5) - 0.40f) * 1.7f, 1.3f);
      float y, rad;
      if (r == 0) y = SKIRT_BOTTOM + 0.15f, rad = 1.0f;
      else {
        float k = (float)(r - 1) / (RINGS - 2);
        /* a ledge just under the cliff, then the body narrowing to its crag */
        float body = 1 - powf(k, 0.7f);
        rad = (r == 1 ? 0.985f : body * (1.0f + 0.35f * lump) + 0.04f * fine) * (r == 2 ? 1.02f : 1.0f);
        y = SKIRT_BOTTOM - 0.25f - k * 7.5f + lump * 1.6f * k - tooth * 4.0f * k + fine * 0.35f * k;
        if (rad < 0.02f) rad = 0.02f;
      }
      float *p = pos + (r * AROUND + a) * 3;
      p[0] = ex * rad, p[1] = y, p[2] = ez * rad;
      radv[r * AROUND + a] = rad;
      float shade = (1.0f - 0.35f * t) * (0.85f + 0.3f * (vnoise((float)a * 0.4f, (float)r * 1.3f) - 0.5f));
      float *c = col + (r * AROUND + a) * 3;
      c[0] = c[1] = c[2] = shade;
    }
  }
  /* hollows: a vertex tucked in further than its neighbours round the ring is shaded */
  for (int r = 1; r < RINGS; r++)
    for (int a = 0; a < AROUND; a++) {
      float m = (radv[r * AROUND + (a + AROUND - 2) % AROUND] + radv[r * AROUND + (a + 2) % AROUND]) * 0.5f;
      float hollow = fminf(1, fmaxf(0, (m - radv[r * AROUND + a]) * 6));
      float *c = col + (r * AROUND + a) * 3;
      c[0] *= 1 - 0.5f * hollow, c[1] *= 1 - 0.5f * hollow, c[2] *= 1 - 0.5f * hollow;
    }
  pos[(nv - 1) * 3] = 0.3f, pos[(nv - 1) * 3 + 1] = SKIRT_BOTTOM - 8.6f, pos[(nv - 1) * 3 + 2] = -0.2f;
  col[(nv - 1) * 3] = col[(nv - 1) * 3 + 1] = col[(nv - 1) * 3 + 2] = 0.4f;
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
  {
    float *zero = calloc((size_t)nv * 2, sizeof(float));
    t3_geometry_set_named_attribute(geo, "lw", t3_attribute_new(T3_FLOAT32, zero, nv, 2));
    free(zero);
  }
  t3_geometry_set_index(geo, t3_attribute_new(T3_UINT16, idx, n, 1));
  t3_geometry_compute_vertex_normals(geo);
  free(pos), free(col), free(idx), free(radv);
  t3_mesh *m = t3_mesh_new(geo, V.land_mat);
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
  t3_attribute *ma = t3_geometry_get_named_attribute(V.water_geo, "motion");
  float *motion = t3_attribute_f32(ma);
  ma->version++;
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
      /* Interpolate cell-centred flux. An eddy turns towards each drain. */
      float *m = motion + (j * G + i) * 4;
      memset(m, 0, 4 * sizeof(float));
      int u = (int)floorf(wx + HALF - 0.5f), v = (int)floorf(wz + HALF - 0.5f);
      for (int z = v; z <= v + 1; z++) for (int x = u; x <= u + 1; x++) {
        if (z < 0 || x < 0 || z >= N || x >= N) continue;
        float dx = wx - cell_x(x), dz = wz - cell_x(z);
        float blend = (1 - fabsf(dx)) * (1 - fabsf(dz));
        float drain = g->hole[z][x] ? fminf(1, g->leak_glow[z][x] * 85) : 0;
        m[0] += blend * (V.drift[z][x][0] - drain * (dx + 2 * dz));
        m[1] += blend * (V.drift[z][x][1] + drain * (2 * dx - dz));
        m[2] += blend * fminf(1, g->ice[z][x] * 8) * fminf(1, g->frost_t / 120.0f);
        m[3] += blend * (drain + fmaxf(0, V.steam_t[z][x]) * 0.65f);
      }
      uv[(j * G + i) * 2] = wx * 0.22f + V.time * 0.015f, uv[(j * G + i) * 2 + 1] = wz * 0.22f + V.time * 0.01f;
    }
  /* the depth the tint reads, smoothed across the cells (two passes of a box blur half a cell wide each way), so a lake
   * shades from its shallows to its middle with no step where one cell's floor meets the next; a dry vertex stays dry */
  {
    static float tmp[G * G], sm[G * G];
    const int R = S / 2;
    for (int pass = 0; pass < 2; pass++) {
      const float *src = pass ? sm : dep;
      for (int j = 0; j < G; j++) {
        float acc = 0;
        int cnt = 0;
        for (int i = -R; i < G + R; i++) {
          int ia = i + R, ib = i - R - 1;
          if (ia >= 0 && ia < G) acc += src[j * G + ia], cnt++;
          if (ib >= 0 && ib < G) acc -= src[j * G + ib], cnt--;
          if (i >= 0 && i < G) tmp[j * G + i] = acc / (float)cnt;
        }
      }
      for (int i = 0; i < G; i++) {
        float acc = 0;
        int cnt = 0;
        for (int j = -R; j < G + R; j++) {
          int ja = j + R, jb = j - R - 1;
          if (ja >= 0 && ja < G) acc += tmp[ja * G + i], cnt++;
          if (jb >= 0 && jb < G) acc -= tmp[jb * G + i], cnt--;
          if (j >= 0 && j < G) sm[j * G + i] = acc / (float)cnt;
        }
      }
    }
    for (int k = 0; k < G * G; k++) dep[k] = dep[k] > 0 ? fmaxf(sm[k], 0.0f) : 0;
  }
  /* the shore: metres from each vertex to the nearest dry ground (the foam line), a two-pass chamfer over the grid */
  {
    t3_attribute *sa = t3_geometry_get_named_attribute(V.water_geo, "shore");
    float *sh = t3_attribute_f32(sa);
    const float st = 1.0f / S, dg = st * 1.41421f, far = 9;
    for (int k = 0; k < G * G; k++) sh[k] = dep[k] < 0.01f ? 0 : far;
    for (int j = 0; j < G; j++)
      for (int i = 0; i < G; i++) {
        float *v = sh + j * G + i;
        if (i > 0) *v = fminf(*v, v[-1] + st);
        if (j > 0) {
          *v = fminf(*v, v[-G] + st);
          if (i > 0) *v = fminf(*v, v[-G - 1] + dg);
          if (i < G - 1) *v = fminf(*v, v[-G + 1] + dg);
        }
      }
    for (int j = G - 1; j >= 0; j--)
      for (int i = G - 1; i >= 0; i--) {
        float *v = sh + j * G + i;
        if (i < G - 1) *v = fminf(*v, v[1] + st);
        if (j < G - 1) {
          *v = fminf(*v, v[G] + st);
          if (i < G - 1) *v = fminf(*v, v[G + 1] + dg);
          if (i > 0) *v = fminf(*v, v[G - 1] + dg);
        }
      }
    sa->version++;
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

/* a tiling value-noise fbm (red, contrast stretched): the land's patches and strata, the clouds, the foam's breaks */
static t3_texture *noise_texture(void) {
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
        float a = hash2(ix % per + o * 101, iy % per), b = hash2((ix + 1) % per + o * 101, iy % per), c = hash2(ix % per + o * 101, (iy + 1) % per),
              d = hash2((ix + 1) % per + o * 101, (iy + 1) % per);
        v += (a + (b - a) * tx + (c - a) * ty + (a - b - c + d) * tx * ty) * amp, tot += amp, amp *= 0.55f;
      }
      v = (v / tot - 0.5f) * 1.9f + 0.5f;
      v = v < 0 ? 0 : v > 1 ? 1 : v;
      uint8_t *p = px + (y * R + x) * 4;
      /* Red wraps for the sky. Green and blue are unique fields spanning
       * the whole plot, with a two-metre margin for current and wind. */
      float u = (float)x / R * 16, w = (float)y / R * 16;
      float a = u + 0.85f * vnoise(u * 0.62f, w * 0.62f + 73);
      float b = w + 0.85f * vnoise(u * 0.57f + 28, w * 0.57f);
      float moss = 0.56f * vnoise(a * 0.51f + b * 0.33f, b * 0.51f - a * 0.33f)
                 + 0.28f * vnoise(a * 1.34f - b * 0.7f, b * 1.34f + a * 0.7f)
                 + 0.16f * vnoise(a * 3.6f, b * 3.6f);
      float fleck = 0.61f * vnoise(a * 2.31f + b * 1.2f, b * 2.31f - a * 1.2f)
                  + 0.39f * vnoise(u * 5.31f - w * 3.7f, w * 5.31f + u * 3.7f);
      p[0] = (uint8_t)lroundf(v * 255);
      p[1] = (uint8_t)lroundf(moss * 255);
      p[2] = (uint8_t)lroundf(fleck * 255);
      p[3] = 255;
    }
  t3_texture *t = t3_data_texture_new(R, R, px);
  free(px);
  t->wrap_s = t->wrap_t = T3_REPEAT;
  t->mag_filter = T3_LINEAR, t->min_filter = T3_LINEAR_MIPMAP_LINEAR;
  t->generate_mipmaps = true;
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
      /* tiling value noise, three octaves: small irregular wavelets, no pattern that repeats across a lake */
      (void)u, (void)v;
      float hv = 0, amp = 1;
      for (int o = 0; o < 3; o++) {
        int per = 6 << o;
        float fx = (float)x / R * per, fy = (float)y / R * per;
        int ix = (int)fx, iy = (int)fy;
        float tx = fx - ix, ty = fy - iy;
        tx = tx * tx * (3 - 2 * tx), ty = ty * ty * (3 - 2 * ty);
        float a = hash2(ix % per + 50 * o, iy % per + 7), b = hash2((ix + 1) % per + 50 * o, iy % per + 7), c = hash2(ix % per + 50 * o, (iy + 1) % per + 7),
              d = hash2((ix + 1) % per + 50 * o, (iy + 1) % per + 7);
        hv += (a + (b - a) * tx + (c - a) * ty + (a - b - c + d) * tx * ty) * amp, amp *= 0.5f;
      }
      hgt[y][x] = hv * 1.6f;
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

/* a carved stone face: granite grain, a chamfer catching the light round the edge, an inset groove and a ring cut in
 * the middle (box faces map it whole) */
static t3_texture *stone_texture(void) {
  enum { R = 128 };
  uint8_t *px = malloc(R * R * 4);
  for (int y = 0; y < R; y++)
    for (int x = 0; x < R; x++) {
      float u = ((float)x + 0.5f) / R, v = ((float)y + 0.5f) / R;
      float e = fminf(fminf(u, 1 - u), fminf(v, 1 - v));
      float grain = 0.55f * vnoise(u * 9, v * 9) + 0.30f * vnoise(u * 23 + 5, v * 23) + 0.15f * vnoise(u * 61, v * 61 + 9);
      float c = 0.78f + 0.32f * (grain - 0.5f);
      if (e < 0.05f) c *= 1.18f;                              /* the chamfer */
      else if (e < 0.075f) c *= 0.80f;                        /* its foot */
      if (e > 0.14f && e < 0.175f) c *= 0.55f;                /* the groove */
      else if (e >= 0.175f && e < 0.19f) c *= 1.12f;          /* its lit lip */
      float dx = u - 0.5f, dy = v - 0.5f, r = sqrtf(dx * dx + dy * dy);
      if (r > 0.16f && r < 0.21f) c *= 0.55f;                 /* the ring */
      else if (r >= 0.21f && r < 0.225f) c *= 1.12f;
      if (r < 0.05f) c *= 0.6f;                               /* the boss's hollow */
      uint8_t *p = px + (y * R + x) * 4;
      p[0] = (uint8_t)lroundf(fminf(1, c * 1.0f) * 255), p[1] = (uint8_t)lroundf(fminf(1, c * 0.93f) * 255), p[2] = (uint8_t)lroundf(fminf(1, c * 0.84f) * 255), p[3] = 255;
    }
  t3_texture *t = t3_data_texture_new(R, R, px);
  free(px);
  t->mag_filter = T3_LINEAR, t->min_filter = T3_LINEAR_MIPMAP_LINEAR, t->generate_mipmaps = true, t->anisotropy = 8;
  return t;
}

static void build_pieces(void) {
  V.piece = t3_group_new();
  cw_node pn = cw_node_new("Node3D", "Piece");
  cw_node_add_child(V.root, pn);
  t3_object_add(cw_node3d_object(pn), V.piece);
  t3_release(V.piece);
  V.block_mat = standard(rgb(0.86f, 0.80f, 0.72f), 0.82f, 0, rgb(1.0f, 0.55f, 0.18f), 0.0f);
  {
    t3_texture *st = stone_texture();
    t3_material_set_map(V.block_mat, st);
    t3_release(st);
  }
  V.wedge_mat = standard(rgb(0.30f, 0.18f, 0.50f), 0.18f, 0.05f, rgb(0.55f, 0.30f, 1.0f), 0.0f);
  V.wedge_mat->flat_shading = true;
  V.cloud_mat = standard(rgb(0.93f, 0.91f, 0.96f), 0.95f, 0, rgb(0.42f, 0.36f, 0.62f), 0.35f);
  V.ember_mat = standard(rgb(1.0f, 0.45f, 0.12f), 0.4f, 0, rgb(1.0f, 0.36f, 0.06f), 1.4f);
  V.breaker_mat = standard(rgb(0.12f, 0.12f, 0.13f), 0.3f, 0.85f, rgb(0, 0, 0), 0);
  V.band_mat = standard(rgb(0.9f, 0.2f, 0.12f), 0.4f, 0, rgb(1.0f, 0.12f, 0.06f), 2.0f);
  V.frost_mat = standard(rgb(0.75f, 0.92f, 1.0f), 0.08f, 0.1f, rgb(0.35f, 0.75f, 1.0f), 1.2f);
  V.column_mat = t3_mesh_basic_material_new(0xffffff);
  V.column_mat->transparent = true, V.column_mat->opacity = 0.10f, V.column_mat->depth_write = false, V.column_mat->blending = 2;
  t3_geometry *box = t3_box_geometry_new(0.9f, RF_UNIT * 0.95f, 0.9f, 1, 1, 1);
  /* carve: a violet crystal, a long point down to cut with and a short one up */
  t3_geometry *wedge = t3_octahedron_geometry_new(0.42f, 0);
  t3_geometry_rotate_y(wedge, PI * 0.25f);
  t3_geometry_scale(wedge, 0.9f, 1.0f, 0.9f);
  {
    /* stretch the lower half: the cutting point */
    float *wp = t3_attribute_f32(wedge->attributes[T3_ATTR_POSITION]);
    int wn = wedge->attributes[T3_ATTR_POSITION]->count;
    for (int i = 0; i < wn; i++) wp[i * 3 + 1] *= wp[i * 3 + 1] < 0 ? 1.55f : 0.55f;
    t3_geometry_compute_vertex_normals(wedge);
  }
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
    V.block_mat->emissive_intensity = 0.10f + 0.05f * sinf(t * 2.0f);
    break;
  case RF_CARVE:
    for (int i = 0; i < p->n; i++) {
      t3_mesh *w = V.wedges[i];
      w->base.visible = true;
      t3_object_set_position(w, cell_x((float)p->cx[i]), y + 0.42f * 1.55f + 0.02f, cell_x((float)p->cz[i]));
      t3_object_set_rotation(w, 0, t * 0.6f, 0);
    }
    V.wedge_mat->emissive_intensity = 0.45f + 0.15f * sinf(t * 2.0f);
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
    /* a few drops already falling from it */
    if (frand() < 0.35f) {
      int c = (int)(frand() * (float)p->n) % p->n;
      float rx = cell_x((float)p->cx[c]) + (frand() - 0.5f) * 0.7f, rz = cell_x((float)p->cz[c]) + (frand() - 0.5f) * 0.7f;
      add_rain_from(rx, rz, y + 0.3f, rf_surface(g, p->cx[c], p->cz[c]) * RF_UNIT);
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
static void set_billboard(t3_instanced_mesh *im, int i, float x, float y, float z, float size, float tall, float spin, t3_color c) {
  float yaw = rf_view_yaw(), pitch = 0.74f;
  t3_quat q = t3_quat_from_euler((t3_euler){ -pitch, yaw, spin, T3_YXZ });
  t3_mat4 m;
  t3_mat4_compose(&m, (t3_vec3){ x, y, z }, q, (t3_vec3){ size, size * tall, size });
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

/* a wisp of steam: starts small at the water, rises in a column, widens and fades out well above the island */
static void puff(float x, float y, float z, float spread) {
  if (V.nsteam >= MAX_STEAM) return;
  particle *p = &V.steam[V.nsteam++];
  *p = (particle){ x + (frand() - 0.5f) * spread, y, z + (frand() - 0.5f) * spread, (frand() - 0.5f) * 0.18f, 2.2f + frand() * 1.6f, (frand() - 0.5f) * 0.18f, 0,
                   1.4f + frand() * 0.9f, 0.16f + frand() * 0.12f, 0.95f, 0.94f, 0.92f };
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
static void add_rain_from(float x, float z, float y_top, float y_land) {
  if (V.nrain >= MAX_RAIN || y_top <= y_land + 0.3f) return;
  V.rain[V.nrain++] = (particle){ x, y_top, z, 0, -14, 0, 0, (y_top - y_land) / 14.0f, 1, 0.6f, 0.75f, 0.95f };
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
      /* steam from every cell the lake had (the view's water still shows it, going down), for a second and a half */
      for (int zz = 0; zz < N; zz++)
        for (int xx = 0; xx < N; xx++)
          if (V.wd[zz][xx] > 0.03f && g->w[zz][xx] < 0.01f) V.steam_t[zz][xx] = 1.5f;
      for (int q = 0; q < 40; q++) spark(x, y + 0.2f, z, 1.0f, 0.55f, 0.2f, 3.0f);
      break;
    case RF_EV_SCORCH:
      for (int q = 0; q < 50; q++) spark(x, y + 0.1f, z, 1.0f, 0.5f, 0.15f, 3.5f);
      for (int q = 0; q < 5; q++) puff(x, y, z, 0.5f);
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
      if (V.wd[e->z][e->x] > 0.02f) add_ring(x, y + 0.03f, z, 1.2f);
      for (int q = 0; q < 16; q++) spark(x, y, z, 0.7f, 0.65f, 0.55f, 1.6f);
      break;
    case RF_EV_CALM:
      for (int zz = 1; zz < N; zz += 3)
        for (int xx = 1; xx < N; xx += 3) puff(cell_x((float)xx), (rf_ground(g, xx, zz) + 0.2f) * RF_UNIT, cell_x((float)zz), 1.2f);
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
  /* boiled cells give off steam while their time lasts, the column shared out so a big lake stays within the budget */
  {
    int cells = 0;
    for (int z = 0; z < N; z++)
      for (int x = 0; x < N; x++) cells += V.steam_t[z][x] > 0;
    float rate = cells ? fminf(9.0f, 150.0f / (float)cells) : 0;
    for (int z = 0; z < N; z++)
      for (int x = 0; x < N; x++) {
        if (V.steam_t[z][x] <= 0) continue;
        V.steam_t[z][x] -= dt;
        if (frand() < rate * dt) puff(cell_x((float)x), (rf_ground(g, x, z) + V.wd[z][x]) * RF_UNIT + 0.05f, cell_x((float)z), 1.0f);
      }
  }
  for (int i = 0; i < V.nsteam;) {
    particle *p = &V.steam[i];
    p->t += dt, p->x += p->vx * dt, p->y += p->vy * dt, p->z += p->vz * dt;
    p->vy *= 1 - 0.5f * dt;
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
    float a = p->t / p->life, fade = a < 0.12f ? a / 0.12f : 1 - (a - 0.12f) / 0.88f;
    fade = fade * fade * 0.24f;
    float s = p->size * 1.6f * (1 + a * 3.0f);
    /* a wisp: tall while it rises fast, rounder as it slows and spreads */
    set_billboard(V.steam_im, k++, p->x, p->y, p->z, s, 1.9f - 0.8f * a, p->vx * 2, rgb(p->r * fade, p->gc * fade, p->b * fade));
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
  /* A curtain forms only along an edge that actually carries water. */
  for (int z = 0; z < N && k < MAX_STREAM; z++)
    for (int x = 0; x < N && k < MAX_STREAM; x++)
      for (int d = 0; d < 4 && k < MAX_STREAM; d++) {
        float strength = V.falls[z][x][d];
        if (strength < 0.025f) continue;
        int dx = (d == 0) - (d == 1), dz = (d == 2) - (d == 3);
        float top = rf_surface(g, x, z) * RF_UNIT, base = rf_surface(g, x+dx, z+dz) * RF_UNIT;
        if (top <= base + 0.04f) continue;
        float ax = cell_x(x) + dx * 0.53f, az = cell_x(z) + dz * 0.53f;
        float width = strength * (0.69f + 0.07f * sinf(V.time * 6 + x + z));
        set_inst(V.stream_im, k++, ax, (top + base) * 0.5f, az, dx ? 0.06f : width,
                 top - base, dz ? 0.06f : width, 0, rgb(0.23f,0.65f,0.9f));
        if (frand() < dt * 8 * strength) add_ring(ax + dx * 0.21f, base + 0.03f, az + dz * 0.21f, 0.35f);
      }
  if (g->course) {
    for (int t = 0; t < 2; t++) {
      int x = t ? RF_TANK_X : RF_SOURCE_X, z = t ? g->tank_z : g->intake_z;
      float y = rf_surface(g, x, z) * RF_UNIT + 0.12f;
      for (int r = 0; r < 3 && kr < MAX_STREAM; r++) {
        float size = 0.22f + 0.1f * r;
        set_inst(V.leakring_im, kr++, cell_x(x), y + 0.08f * r, cell_x(z), size, 1, size, 0,
                 t ? rgb(1.0f, 0.48f, 0.05f) : rgb(0.05f, 0.68f, 1.0f));
      }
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

enum { VEIL_U = 112, VEIL_W = 9 };
static void build_veil(void) {
  enum { U = VEIL_U, W = VEIL_W };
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
  enum { U = VEIL_U, W = VEIL_W };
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
      /* a curtain of light hung in an arc behind the island, from below its rim up over it, folding slowly: its
       * bright lower hem, rays rising from it, green into teal into violet */
      float ang = V.yaw + 0.42f + (s - 0.5f) * 2.5f;
      float fold = 0.9f * sinf(s * 6.0f + t * 0.25f) + 0.4f * sinf(s * 13.0f - t * 0.18f);
      float r = 9.6f + fold;
      float *p = pos + (w * U + u) * 3;
      p[0] = -sinf(ang) * r, p[2] = -cosf(ang) * r;
      p[1] = -6.5f + v * 11.0f + 0.5f * sinf(s * 5 - t * 0.3f);
      float ends = sinf(s * PI);
      ends *= ends;
      float hem = v < 0.12f ? v / 0.12f : powf(1 - (v - 0.12f) / 0.88f, 1.6f);
      float ray = 0.55f + 0.45f * sinf(s * 46.0f + 2.0f * sinf(s * 9.0f + t * 0.21f) + t * 0.15f);
      float a = V.veil_a * ends * hem * ray * 1.1f;
      float *c = col + (w * U + u) * 3;
      c[0] = (0.10f + 0.75f * v * v) * a, c[1] = (1.15f - 0.95f * v) * a, c[2] = (0.45f + 0.65f * v) * a;
    }
  V.veil_geo->attributes[T3_ATTR_POSITION]->version++;
  V.veil_geo->attributes[T3_ATTR_COLOR]->version++;
}

/* ── the camera ──────────────────────────────────────────────────────── */
static void frame_camera(float dt, int quarter) {
  V.yaw_goal = (float)quarter * PI * 0.5f;
  float d = V.yaw_goal - V.yaw;
  V.yaw += d * fminf(1, dt * 6);
  float yaw = V.yaw + 0.42f, pitch = 0.74f, dist = 25.2f;
  /* the look point stands a little left of the island's middle: seen at this yaw its outline leans left, and this puts
   * the outline's own middle in the middle of the screen */
  float side = -0.7f;
  V.at[0] = cosf(yaw) * side, V.at[1] = -0.4f, V.at[2] = -sinf(yaw) * side;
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

bool rf_view_cell_at(const rf_game *g, float sx, float sy, bool clamp, int *cx, int *cz) {
  /* the camera's basis, as rf_view_project has it, and the ray through the point */
  float f[3] = { V.at[0] - V.eye[0], V.at[1] - V.eye[1], V.at[2] - V.eye[2] };
  float fl = sqrtf(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
  f[0] /= fl, f[1] /= fl, f[2] /= fl;
  float r[3] = { -f[2], 0, f[0] }, rl = sqrtf(r[0] * r[0] + r[2] * r[2]);
  r[0] /= rl, r[2] /= rl;
  float u[3] = { r[1] * f[2] - r[2] * f[1], r[2] * f[0] - r[0] * f[2], r[0] * f[1] - r[1] * f[0] };
  float th = tanf(34.0f * PI / 180 * 0.5f);
  float a = (sx - 960) / 960 * th * (16.0f / 9), b = -(sy - 540) / 540 * th;
  float d[3] = { f[0] + r[0] * a + u[0] * b, f[1] + r[1] * a + u[1] * b, f[2] + r[2] * a + u[2] * b };
  float dl = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
  d[0] /= dl, d[1] /= dl, d[2] /= dl;
  /* march it over the heightfield, a few centimetres a step */
  for (float t = 10; t < 60; t += 0.04f) {
    float x = V.eye[0] + d[0] * t, y = V.eye[1] + d[1] * t, z = V.eye[2] + d[2] * t;
    int ix = (int)floorf(x + HALF), iz = (int)floorf(z + HALF);
    if (ix < 0 || iz < 0 || ix >= N || iz >= N) {
      if (y < -0.5f) break;
      continue;
    }
    if (y <= rf_surface(g, ix, iz) * RF_UNIT) { *cx = ix, *cz = iz; return true; }
  }
  if (!clamp || d[1] > -0.01f) return false;
  float t = -V.eye[1] / d[1];
  int ix = (int)floorf(V.eye[0] + d[0] * t + HALF), iz = (int)floorf(V.eye[2] + d[2] * t + HALF);
  *cx = ix < 0 ? 0 : ix >= N ? N - 1 : ix, *cz = iz < 0 ? 0 : iz >= N ? N - 1 : iz;
  return true;
}

/* ── the dome: the dusk sky round the island and the sea of cloud far under it (shaders/rfsky.mjs) ── */
static void build_dome(void) {
  t3_geometry *geo = t3_sphere_geometry_new(400, 48, 32);
  V.sky_mat = t3_mesh_lambert_material_new(0xffffff);
  V.sky_mat->side = T3_BACK_SIDE, V.sky_mat->depth_write = false, V.sky_mat->fog = false;
  static const cw_surface_param sp[] = { { "sun", CW_SURFACE_VEC4, .value = { 0.88f, 0.26f, -0.39f, 0 } }, { "noise", CW_SURFACE_TEXTURE } };
  cw_surface_register(&(cw_surface_desc){ .name = "rfsky", .params = sp, .param_count = 2 });
  cw_surface_apply(V.sky_mat, "rfsky");
  cw_surface_set_texture(V.sky_mat, "rfsky", "noise", V.noise);
  t3_mesh *mesh = t3_mesh_new(geo, V.sky_mat);
  mesh->base.cast_shadow = mesh->base.receive_shadow = false, mesh->base.render_order = -100, mesh->base.frustum_culled = false;
  t3_object_set_position(mesh, 0, -20, 0);
  cw_node node = cw_node_new("Node3D", "Dome");
  cw_node_add_child(V.root, node);
  t3_object_add(cw_node3d_object(node), mesh);
  t3_release(mesh), t3_release(geo);
}

/* ── the frame ───────────────────────────────────────────────────────── */
void rf_view_reset(void) {
  memset(V.damp, 0, sizeof V.damp);
  memset(V.drift, 0, sizeof V.drift);
  memset(V.falls, 0, sizeof V.falls);
  memset(V.wd, 0, sizeof V.wd), memset(V.glow, 0, sizeof V.glow), memset(V.steam_t, 0, sizeof V.steam_t);
  V.nsteam = V.nrain = V.nring = V.nspark = 0;
  V.land_version = -1;
}

void rf_view_frame(const rf_game *g, float alpha, float dt, int cam_quarter, bool playing) {
  V.time += dt;
  /* the sun the sky drives the light with: the dome's glow, the water's mirror and the cloud's light all follow it */
  {
    cw_sky_state sky;
    cw_sky_get_state(cw_scene_app_tree(), &sky);
    if (sky.active) V.sun[0] = sky.sun_direction.x, V.sun[1] = sky.sun_direction.y, V.sun[2] = sky.sun_direction.z;
    V.sun[3] = V.time;
    cw_surface_set(V.sky_mat, "rfsky", "sun", V.sun, 4);
    cw_surface_set(V.water_mat, "rfwater", "sun", V.sun, 4);
    cw_surface_set_global("rfland", "time", &V.time, 1);
  }
  /* the shown water eases toward the rules' (rises quickly, drains over a second or so) */
  for (int z = 0; z < N; z++)
    for (int x = 0; x < N; x++) {
      float w = g->w[z][x] + g->ice[z][x], d = w - V.wd[z][x];
      V.wd[z][x] += d * fminf(1, dt * (d > 0 ? 10.0f : 2.2f));
      V.damp[z][x] = fmaxf(fminf(1, V.wd[z][x] * 4), V.damp[z][x] - dt * 0.12f);
      for (int d = 0; d < 2; d++) {
        float velocity = g->current[z][x][d] * 12;
        V.drift[z][x][d] += (velocity / (1 + fabsf(velocity)) - V.drift[z][x][d]) * fminf(1, dt * 9);
      }
      for (int d = 0; d < 4; d++)
        V.falls[z][x][d] = fmaxf(fminf(1, g->cascade[z][x][d] * 35), V.falls[z][x][d] - dt * 1.7f);
      float goal = g->warn_cells[z][x] ? 1.0f : 0;
      V.glow[z][x] += (goal - V.glow[z][x]) * fminf(1, dt * 2.5f);
    }
  if (g->land_version != V.land_version) {
    V.land_version = g->land_version;
    build_land(g);
  }
  colour_land(g);
  build_water(g);
  /* Individual frozen cells shade through the motion attribute. */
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
}
void rf_view_counts(int *steam, int *rain, int *streams) { *steam = V.nsteam, *rain = V.nrain, *streams = V.nstream; }

void rf_view_init(cw_node root) {
  memset(&V, 0, sizeof V);
  V.rng = 12345;
  V.root = root;
  V.land_version = -1;
  V.cam = cw_node_get(root, "Main/Camera");
  V.sun[0] = 0.88f, V.sun[1] = 0.26f, V.sun[2] = -0.39f;
  {
    /* the sun's light: along the sky's sun, its shadow camera out that way looking at the island */
    cw_sky_state sky;
    cw_sky_get_state(cw_scene_app_tree(), &sky);
    if (sky.active) V.sun[0] = sky.sun_direction.x, V.sun[1] = sky.sun_direction.y, V.sun[2] = sky.sun_direction.z;
    cw_node sun = cw_node_get(root, "Main/Sun");
    if (cw_node_valid(sun)) {
      cw_node3d_set_position(sun, (t3_vec3){ V.sun[0] * 30, V.sun[1] * 30, V.sun[2] * 30 });
      cw_node3d_look_at(sun, (t3_vec3){ 0, -1, 0 }, (t3_vec3){ 0, 1, 0 });
    }
  }
  V.noise = noise_texture();
  /* the land, its cliffs and the hanging rock: one material, the rfland surface */
  {
    static const cw_surface_param lp[] = { { "noise", CW_SURFACE_TEXTURE }, { "time", CW_SURFACE_FLOAT } };
    cw_surface_register(&(cw_surface_desc){ .name = "rfland", .params = lp, .param_count = 2 });
  }
  V.land_geo = grid_geometry(true, true);
  {
    float *zero = calloc((size_t)G * G * 2, sizeof(float));
    t3_geometry_set_named_attribute(V.land_geo, "lw", t3_attribute_new(T3_FLOAT32, zero, G * G, 2));
    free(zero);
  }
  V.land_mat = t3_mesh_standard_material_new(0xffffff);
  V.land_mat->vertex_colors = true, V.land_mat->roughness = 0.92f;
  cw_surface_apply(V.land_mat, "rfland");
  cw_surface_set_texture(V.land_mat, "rfland", "noise", V.noise);
  V.land = t3_mesh_new(V.land_geo, V.land_mat);
  proc_node("Land", V.land, true);
  t3_release(V.land);
  V.skirt_geo = skirt_geometry();
  V.skirt = t3_mesh_new(V.skirt_geo, V.land_mat);
  V.skirt->base.frustum_culled = false;
  proc_node("Cliffs", V.skirt, true);
  t3_release(V.skirt);
  t3_release(V.skirt_geo);
  build_rock();
  /* a cool fill from the side away from the sun, so the shaded faces read blue against the warm lit ones */
  {
    t3_light *fill = t3_directional_light_new(0x6f86d8, 0.55f);
    t3_object_set_position(fill, -6, 9, 10);
    cw_node fn = cw_node_new("Node3D", "Fill");
    cw_node_add_child(V.root, fn);
    t3_object_add(cw_node3d_object(fn), fill);
    t3_release(fill);
  }
  /* the water */
  V.water_geo = grid_geometry(false, true);
  {
    float *zero = calloc((size_t)G * G * 4, sizeof(float));
    t3_geometry_set_named_attribute(V.water_geo, "motion", t3_attribute_new(T3_FLOAT32, zero, G * G, 4));
    t3_geometry_set_named_attribute(V.water_geo, "depth", t3_attribute_new(T3_FLOAT32, zero, G * G, 1));
    t3_geometry_set_named_attribute(V.water_geo, "shore", t3_attribute_new(T3_FLOAT32, zero, G * G, 1));
    free(zero);
    static const cw_surface_param wp[] = {
      { "shallow", CW_SURFACE_COLOR, .value = { 0.28f, 0.95f, 0.79f, 1 } },
      { "deep", CW_SURFACE_COLOR, .value = { 0.008f, 0.27f, 0.40f, 1 } },
      { "foam", CW_SURFACE_COLOR, .value = { 0.95f, 0.97f, 1.0f, 0.28f } },
      { "sun", CW_SURFACE_VEC4, .value = { 0.88f, 0.26f, -0.39f, 0 } },
      { "noise", CW_SURFACE_TEXTURE },
      { "ripples", CW_SURFACE_TEXTURE },
    };
    cw_surface_register(&(cw_surface_desc){ .name = "rfwater", .params = wp, .param_count = 6 });
  }
  V.water_mat = t3_mesh_physical_material_new(0xffffff);
  V.water_mat->roughness = 0.03f, V.water_mat->metalness = 0;
  V.water_mat->transmission = 1.0f, V.water_mat->ior = 1.333f, V.water_mat->thickness = 0.5f;
  V.water_mat->attenuation_color = rgb(0.45f, 0.80f, 0.80f), V.water_mat->attenuation_distance = 2.0f;
  V.water_mat->specular_intensity = 1.0f;
  V.ripples = ripple_texture();
  cw_surface_apply(V.water_mat, "rfwater");
  cw_surface_set_texture(V.water_mat, "rfwater", "noise", V.noise);
  cw_surface_set_texture(V.water_mat, "rfwater", "ripples", V.ripples); /* read in world metres by the surface */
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
