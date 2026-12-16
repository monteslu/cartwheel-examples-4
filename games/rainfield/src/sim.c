/* rainfield's rules (sim.h). */
#include "sim.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define N RF_N

/* ── shapes: offsets from the pivot cell, which the piece turns about ─────── */
typedef struct { int n; int x[4], z[4]; } shape;
static const shape RAISE_SHAPES[] = {
  { 4, { -1, 0, 1, 2 }, { 0, 0, 0, 0 } },  /* a bar */
  { 4, { -1, 0, 1, 1 }, { 0, 0, 0, 1 } },  /* a hook */
  { 4, { -1, -1, 0, 1 }, { 1, 0, 0, 0 } }, /* the other hook */
  { 4, { -1, 0, 1, 0 }, { 0, 0, 0, 1 } },  /* a tee */
  { 4, { 0, 1, 0, 1 }, { 0, 0, 1, 1 } },   /* a block */
};
static const shape CARVE_SHAPES[] = {
  { 4, { -1, 0, 1, 2 }, { 0, 0, 0, 0 } },
  { 4, { 0, 1, 0, 1 }, { 0, 0, 1, 1 } },
};
static const shape CLOUD_SHAPES[] = {
  { 4, { 0, 1, 0, 1 }, { 0, 0, 1, 1 } },
  { 3, { -1, 0, 1 }, { 0, 0, 0 } },
};
static const shape ONE = { 1, { 0 }, { 0 } };

static const shape *shape_of(rf_kind k, int s, int *count) {
  switch (k) {
  case RF_RAISE: *count = 5; return &RAISE_SHAPES[s % 5];
  case RF_CARVE: *count = 2; return &CARVE_SHAPES[s % 2];
  case RF_CLOUD: *count = 2; return &CLOUD_SHAPES[s % 2];
  default: *count = 1; return &ONE;
  }
}
int rf_shape_count(rf_kind kind) { int c; shape_of(kind, 0, &c); return c; }

int rf_shape_cells(rf_kind kind, int s, int rot, int cx[4], int cz[4]) {
  int c;
  const shape *sh = shape_of(kind, s, &c);
  for (int i = 0; i < sh->n; i++) {
    int x = sh->x[i], z = sh->z[i];
    for (int r = 0; r < (rot & 3); r++) { int t = x; x = -z, z = t; }
    cx[i] = x, cz[i] = z;
  }
  return sh->n;
}

const char *rf_kind_name(rf_kind k) {
  static const char *n[] = { "raise", "carve", "cloud", "ember", "breaker", "frost" };
  return k < RF_KIND_COUNT ? n[k] : "?";
}

/* ── random ──────────────────────────────────────────────────────────── */
static uint32_t rnd(rf_game *g) {
  uint32_t x = g->rng;
  x ^= x << 13, x ^= x >> 17, x ^= x << 5;
  return g->rng = x ? x : 0x9e3779b9u;
}
static float rndf(rf_game *g) { return (float)(rnd(g) >> 8) / 16777216.0f; }

static void ev(rf_game *g, rf_ev_kind k, int x, int z, float amount, int64_t pts) {
  if (g->nev < RF_MAX_EVENTS) g->ev[g->nev++] = (rf_event){ k, x, z, amount, pts };
}

/* ── the pieces' order ──────────────────────────────────────────────────── */
/* the opening: bars and hooks to wall the plot, then rain clouds, then an ember (a newcomer's first minute) */
static const struct { rf_kind k; int s; } INTRO[] = {
  { RF_RAISE, 0 }, { RF_RAISE, 0 }, { RF_RAISE, 1 }, { RF_RAISE, 0 }, { RF_RAISE, 0 }, { RF_RAISE, 2 },
  { RF_RAISE, 0 }, { RF_RAISE, 1 }, { RF_CLOUD, 0 }, { RF_RAISE, 0 }, { RF_RAISE, 2 }, { RF_CLOUD, 0 },
  { RF_RAISE, 0 }, { RF_CLOUD, 1 }, { RF_EMBER, 0 }, { RF_RAISE, 3 },
};
#define INTRO_N ((int)(sizeof INTRO / sizeof INTRO[0]))

int rf_cloud_gap(int level) {
  return 6 * RF_TPS - (level - 1) * 2 * RF_TPS / 9; /* 6 s at level 1 to 4 s at level 10 */
}

static void pick_next(rf_game *g, rf_kind *k, int *s) {
  if (!g->no_intro && g->intro < INTRO_N) {
    *k = INTRO[g->intro].k, *s = INTRO[g->intro].s;
    g->intro++;
    if (*k == RF_CLOUD) g->cloud_at = g->tick;
    return;
  }
  if (g->course) {
    int j = g->dealt++ % 6;
    *k = j == 2 || j == 4 ? RF_RAISE : RF_CARVE;
    *s = j == 4 ? 4 : j == 3 ? 1 : 0;
    return;
  }
  if (g->rebuild > 0) { /* after a calm: bars and hooks for the rim */
    static const int rs[] = { 0, 1, 0, 2 };
    *k = RF_RAISE, *s = rs[g->rebuild & 3];
    g->rebuild--;
    return;
  }
  /* weights by level: frost from level 2, more breakers and carves later */
  int L = g->level;
  /* embers thin out as the levels go on (11 at level 1, 2 at level 10), so the lakes must be held longer */
  int wt[RF_KIND_COUNT] = { 44, 7 + L, 22, 12 - L, 4 + L, L >= 2 ? 4 : 0 };
  /* the clouds keep to the clock: none dealt within rf_cloud_gap of the last (the control deals them by weight alone) */
  if (!g->no_intro && g->tick - g->cloud_at < rf_cloud_gap(L)) wt[RF_CLOUD] = 0;
  /* so do the breakers, half as often again: quick hands earn more stones between them, not more holes */
  if (!g->no_intro && g->tick - g->breaker_at < rf_cloud_gap(L) * 3 / 2) wt[RF_BREAKER] = 0;
  if (g->spike_level == L) wt[RF_CLOUD] = 60, wt[RF_BREAKER] *= 4; /* the control's spike: clouds with no gap, breakers */
  /* an ember is owed when there is a lot of water and none is coming (more water each level before it is) */
  if (g->lake_volume > 12.0f + 5.0f * (float)L) {
    bool have = false;
    for (int i = 0; i < RF_QUEUE; i++) have |= g->next[i] == RF_EMBER;
    if (!have && g->cur.kind != RF_EMBER) wt[RF_EMBER] += 10;
  }
  int sum = 0;
  for (int i = 0; i < RF_KIND_COUNT; i++) sum += wt[i];
  int r = (int)(rnd(g) % (uint32_t)sum);
  int kk = 0;
  while (r >= wt[kk]) r -= wt[kk++];
  *k = (rf_kind)kk;
  *s = (int)(rnd(g) % (uint32_t)rf_shape_count(*k));
  if (*k == RF_CLOUD) g->cloud_at = g->tick;
  if (*k == RF_BREAKER) g->breaker_at = g->tick;
}

static void place_cells(rf_piece *p) {
  int cx[4], cz[4];
  p->n = rf_shape_cells(p->kind, p->shape, p->rot, cx, cz);
  for (int i = 0; i < p->n; i++) p->cx[i] = p->x + cx[i], p->cz[i] = p->z + cz[i];
}
/* shift a piece back onto the board */
static void kick(rf_piece *p) {
  place_cells(p);
  int dx = 0, dz = 0;
  for (int i = 0; i < p->n; i++) {
    if (p->cx[i] + dx < 0) dx = -p->cx[i];
    if (p->cx[i] + dx >= N) dx = N - 1 - p->cx[i];
    if (p->cz[i] + dz < 0) dz = -p->cz[i];
    if (p->cz[i] + dz >= N) dz = N - 1 - p->cz[i];
  }
  p->x += dx, p->z += dz;
  place_cells(p);
}

static void spawn(rf_game *g) {
  rf_piece *p = &g->cur;
  memset(p, 0, sizeof *p);
  p->kind = g->next[0], p->shape = g->next_shape[0];
  for (int i = 0; i + 1 < RF_QUEUE; i++) g->next[i] = g->next[i + 1], g->next_shape[i] = g->next_shape[i + 1];
  pick_next(g, &g->next[RF_QUEUE - 1], &g->next_shape[RF_QUEUE - 1]);
  p->x = N / 2 - 1, p->z = N / 2 - 1, p->rot = 0, p->y = RF_SPAWN_Y;
  kick(p);
}

float rf_landing_y(const rf_game *g, const rf_piece *p) {
  float y = 0;
  for (int i = 0; i < p->n; i++) {
    int x = p->cx[i], z = p->cz[i];
    float s = rf_surface(g, x, z);
    if (s > y) y = s;
  }
  return y;
}

float rf_fall_speed(const rf_game *g) {
  float v = 1.6f + 0.28f * (float)(g->level - 1);
  return v > 4.2f ? 4.2f : v;
}

float rf_refund(int level) { return 1.0f - 0.05f * (float)(level - 1); }

/* ticks between drops of rain: the rate climbs in even steps, from 2.1 a second at level 1 to 8 at level 10 */
int rf_rain_every(int level) { return (int)lroundf(60.0f / (2.1f + 0.65f * (float)(level - 1))); }

int rf_mult_lakes(const rf_game *g) { return g->lakes > 1 ? g->lakes : 1; }
int rf_mult_lilies(const rf_game *g) { return 1 + g->lilies; }
int rf_mult_aurora(const rf_game *g) { return g->aurora ? 3 : 1; }
static int mult(const rf_game *g) { return rf_mult_lakes(g) * g->level * rf_mult_lilies(g) * rf_mult_aurora(g); }

static void gain(rf_game *g, int64_t pts) {
  if (pts <= 0) return;
  g->score += pts;
  g->last_gain = pts, g->last_gain_t = 90;
  if (g->score > g->best) g->best = g->score;
}

/* ── the land ────────────────────────────────────────────────────────── */
static float land_volume(const rf_game *g) {
  int s = 0;
  for (int z = 0; z < N; z++)
    for (int x = 0; x < N; x++) s += g->h[z][x];
  return (float)s;
}
static float tremor_cap(int level) { return 150.0f - 4.0f * (float)(level - 1); }

/* which cells a settling would lower: the tallest first (the rim only when it stands two above the inside), one unit
 * at a time, until the land is under 72% of the cap (so a low wall survives and only peaks fall). Fills drop[][] with the units each cell loses. */
static void plan_settle(const rf_game *g, int8_t drop[N][N]) {
  memset(drop, 0, sizeof(int8_t) * N * N);
  int8_t h[N][N];
  memcpy(h, g->h, sizeof h);
  float land = land_volume(g), target = 0.72f * g->tremor_cap;
  int guard = 0;
  while (land > target && guard++ < 2000) {
    int best = -1, bx = 0, bz = 0;
    /* ties: the one nearest the middle keeps the rim, the cells most likely to be holding water */
    for (int z = 0; z < N; z++)
      for (int x = 0; x < N; x++) {
        int edge = x == 0 || z == 0 || x == N - 1 || z == N - 1;
        int score = h[z][x] * 4 - edge * 6; /* the rim goes only when it stands two above the rest */
        if (h[z][x] > 0 && score > best) best = score, bx = x, bz = z;
      }
    if (best < 0) break;
    h[bz][bx]--, drop[bz][bx]++, land -= 1;
  }
}

static void mark_warn(rf_game *g) {
  int8_t drop[N][N];
  plan_settle(g, drop);
  for (int z = 0; z < N; z++)
    for (int x = 0; x < N; x++) g->warn_cells[z][x] = drop[z][x] > 0;
}

static void settle(rf_game *g) {
  if (g->harsh_quake) {
    for (int z = 0; z < N; z++)
      for (int x = 0; x < N; x++) g->h[z][x] = (int8_t)(g->h[z][x] / 2);
  } else {
    int8_t drop[N][N];
    plan_settle(g, drop);
    for (int z = 0; z < N; z++)
      for (int x = 0; x < N; x++) g->h[z][x] = (int8_t)(g->h[z][x] - drop[z][x]);
  }
  memset(g->warn_cells, 0, sizeof g->warn_cells);
  g->settles++;
  g->land_version++;
  ev(g, RF_EV_SETTLE, N / 2, N / 2, 0, 0);
}

/* ── water ───────────────────────────────────────────────────────────── */
static const int DX[4] = { 1, -1, 0, 0 }, DZ[4] = { 0, 0, 1, -1 };

/* the cells of the body of liquid water at (x, z) (4-connected, deeper than a film), into list; returns the count */
static int body_at(const rf_game *g, int x0, int z0, uint8_t mark[N][N], int *lx, int *lz) {
  if (g->w[z0][x0] <= RF_WET || g->hole[z0][x0]) return 0;
  int n = 0, head = 0;
  lx[n] = x0, lz[n] = z0, n++, mark[z0][x0] = 1;
  while (head < n) {
    int x = lx[head], z = lz[head];
    head++;
    for (int d = 0; d < 4; d++) {
      int nx = x + DX[d], nz = z + DZ[d];
      if (nx < 0 || nz < 0 || nx >= N || nz >= N || mark[nz][nx]) continue;
      if (g->w[nz][nx] <= RF_WET || g->hole[nz][nx]) continue;
      mark[nz][nx] = 1;
      lx[n] = nx, lz[n] = nz, n++;
    }
  }
  return n;
}

static void find_lakes(rf_game *g) {
  uint8_t mark[N][N];
  memset(mark, 0, sizeof mark);
  memset(g->lake_of, 0, sizeof g->lake_of);
  int lx[N * N], lz[N * N];
  int lakes = 0, lilies = 0;
  float lv = 0, total = 0;
  g->nlake = 0;
  for (int z = 0; z < N; z++)
    for (int x = 0; x < N; x++) {
      total += g->w[z][x];
      if (mark[z][x]) continue;
      int n = body_at(g, x, z, mark, lx, lz);
      if (!n) continue;
      float v = 0, cx = 0, cz = 0;
      for (int i = 0; i < n; i++) v += g->w[lz[i]][lx[i]], cx += (float)lx[i], cz += (float)lz[i];
      if (v < RF_LAKE_MIN || g->nlake >= 24) continue;
      rf_lake *L = &g->lake[g->nlake++];
      L->cells = n, L->volume = v, L->depth_mean = v / (float)n, L->cx = cx / (float)n, L->cz = cz / (float)n, L->id = g->nlake;
      L->lily = n >= RF_LILY_CELLS && L->depth_mean >= RF_LILY_DEPTH;
      for (int i = 0; i < n; i++) g->lake_of[lz[i]][lx[i]] = (uint8_t)g->nlake;
      lakes++, lilies += L->lily, lv += v;
    }
  bool aurora = lv >= RF_AURORA_VOLUME;
  if (lakes != g->lakes && g->state == RF_PLAY) ev(g, RF_EV_LAKES, 0, 0, (float)lakes, 0);
  if (lilies > g->lilies && g->state == RF_PLAY) ev(g, RF_EV_LILY, 0, 0, (float)lilies, 0);
  if (aurora && !g->aurora && g->state == RF_PLAY) ev(g, RF_EV_AURORA, 0, 0, lv, 0);
  g->lakes = lakes, g->lilies = lilies, g->aurora = aurora, g->lake_volume = lv, g->water_total = total;
  if (lakes > g->max_lakes_level) g->max_lakes_level = lakes;
}

static void flow(rf_game *g) {
  memset(g->current, 0, sizeof g->current);
  memset(g->cascade, 0, sizeof g->cascade);
  memset(g->leak, 0, sizeof g->leak);
  const float K = 0.21f, KE = 0.06f;
  float out[N][N][5];
  for (int sub = 0; sub < 2; sub++) {
    memset(out, 0, sizeof out);
    for (int z = 0; z < N; z++)
      for (int x = 0; x < N; x++) {
        float w = g->w[z][x];
        if (w <= 0) continue;
        if (g->hole[z][x]) { /* a hole: the water falls through */
          out[z][x][4] = w * 0.22f;
          continue;
        }
        float s = rf_surface(g, x, z), tot = 0;
        for (int d = 0; d < 4; d++) {
          int nx = x + DX[d], nz = z + DZ[d];
          float f;
          if (nx < 0 || nz < 0 || nx >= N || nz >= N) f = KE * w; /* over the edge */
          else {
            float diff = s - rf_surface(g, nx, nz);
            f = diff > 0 ? K * diff : 0;
          }
          out[z][x][d] = f, tot += f;
        }
        if (tot > w * 0.98f) {
          float k = w * 0.98f / tot;
          for (int d = 0; d < 4; d++) out[z][x][d] *= k;
        }
      }
    for (int z = 0; z < N; z++)
      for (int x = 0; x < N; x++) {
        for (int d = 0; d < 4; d++) {
          float f = out[z][x][d];
          if (f <= 0) continue;
          g->w[z][x] -= f;
          int nx = x + DX[d], nz = z + DZ[d];
          if (nx < 0 || nz < 0 || nx >= N || nz >= N) g->leak[z][x] += f;
          else {
            float fall = rf_ground(g, x, z) - rf_surface(g, nx, nz);
            if (fall > 0.1f) g->cascade[z][x][d] += f;
            g->w[nz][nx] += f;
            g->current[nz][nx][0] += f * DX[d];
            g->current[nz][nx][1] += f * DZ[d];
          }
          g->current[z][x][0] += f * DX[d];
          g->current[z][x][1] += f * DZ[d];
        }
        if (out[z][x][4] > 0) g->w[z][x] -= out[z][x][4], g->leak[z][x] += out[z][x][4];
      }
  }
  float lost = 0;
  for (int z = 0; z < N; z++)
    for (int x = 0; x < N; x++) {
      float w = g->w[z][x];
      /* a thin film with nowhere to go soaks into the moss */
      if (w > 0 && w < RF_WET * 0.5f) w -= 0.0004f;
      if (w < 0.002f) w = 0;
      g->w[z][x] = w;
      lost += g->leak[z][x];
      g->leak_glow[z][x] += (g->leak[z][x] - g->leak_glow[z][x]) * (g->leak[z][x] > g->leak_glow[z][x] ? 0.3f : 0.02f);
    }
  g->leaked_total += lost;
  g->spill += lost;
}

/* ── landing ─────────────────────────────────────────────────────────── */
static void boil_body(rf_game *g, int x, int z) {
  uint8_t mark[N][N];
  memset(mark, 0, sizeof mark);
  int lx[N * N], lz[N * N];
  int n = body_at(g, x, z, mark, lx, lz);
  float v = 0;
  for (int i = 0; i < n; i++) v += g->w[lz[i]][lx[i]], g->w[lz[i]][lx[i]] = 0;
  g->boiled_total += v, g->boils++;
  float refund = v * rf_refund(g->level);
  g->spill -= refund;
  if (g->spill < 0) g->spill = 0;
  int64_t pts = (int64_t)lroundf(v * 40.0f) * mult(g);
  gain(g, pts);
  ev(g, RF_EV_BOIL, x, z, v, pts);
}

static void land_piece(rf_game *g) {
  rf_piece *p = &g->cur;
  g->pieces++;
  ev(g, RF_EV_LAND, p->cx[0], p->cz[0], (float)p->kind, 0);
  switch (p->kind) {
  case RF_RAISE: {
    int rep = 0;
    for (int i = 0; i < p->n; i++) {
      int x = p->cx[i], z = p->cz[i];
      if (g->hole[z][x]) { g->hole[z][x] = 0, rep++; continue; } /* a raise mends a hole instead of lifting it */
      if (g->h[z][x] < RF_HMAX) g->h[z][x]++;
    }
    if (rep) {
      g->repairs += rep;
      int64_t pts = 50 * rep * g->level;
      gain(g, pts);
      ev(g, RF_EV_REPAIR, p->cx[0], p->cz[0], (float)rep, pts);
    }
    ev(g, RF_EV_RAISE, p->cx[0], p->cz[0], 0, 0);
    break;
  }
  case RF_CARVE:
    for (int i = 0; i < p->n; i++) {
      int x = p->cx[i], z = p->cz[i];
      if (g->h[z][x] > 0) g->h[z][x]--;
    }
    ev(g, RF_EV_CARVE, p->cx[0], p->cz[0], 0, 0);
    break;
  case RF_CLOUD:
    for (int i = 0; i < p->n; i++) g->w[p->cz[i]][p->cx[i]] += 10.0f / (float)p->n;
    g->poured_total += 10.0f;
    if (!g->rain_on_at || g->rain_on_at > g->tick + 12 * RF_TPS) g->rain_on_at = g->tick + 12 * RF_TPS;
    ev(g, RF_EV_CLOUD, p->cx[0], p->cz[0], 10.0f, 0);
    break;
  case RF_EMBER: {
    int x = p->cx[0], z = p->cz[0];
    if (g->ice[z][x] > 0) { /* ice melts, nothing boils */
      g->frost_t = 1;
      ev(g, RF_EV_MELT, x, z, 0, 0);
    } else if (g->w[z][x] > RF_WET && !g->hole[z][x]) {
      boil_body(g, x, z);
    } else {
      /* dry: it scorches a shallow dip, no hole */
      g->w[z][x] = 0;
      if (g->h[z][x] > 0) g->h[z][x]--;
      for (int d = 0; d < 4; d++) {
        int nx = x + DX[d], nz = z + DZ[d];
        if (nx >= 0 && nz >= 0 && nx < N && nz < N && g->h[nz][nx] > 0) g->h[nz][nx]--;
      }
      ev(g, RF_EV_SCORCH, x, z, 0, 0);
    }
    break;
  }
  case RF_BREAKER: {
    int x = p->cx[0], z = p->cz[0];
    g->hole[z][x] = 1;
    if (g->h[z][x] > 0) g->h[z][x]--;
    for (int d = 0; d < 4; d++) {
      int nx = x + DX[d], nz = z + DZ[d];
      if (nx >= 0 && nz >= 0 && nx < N && nz < N && g->h[nz][nx] > 0) g->h[nz][nx]--;
    }
    g->breaks++;
    ev(g, RF_EV_BREAK, x, z, 0, 0);
    break;
  }
  case RF_FROST: {
    int x = p->cx[0], z = p->cz[0];
    uint8_t mark[N][N];
    memset(mark, 0, sizeof mark);
    int lx[N * N], lz[N * N];
    int n = body_at(g, x, z, mark, lx, lz);
    if (!n && g->nlake) { /* not on water: it seeks the biggest lake */
      int bi = 0;
      for (int i = 1; i < g->nlake; i++)
        if (g->lake[i].volume > g->lake[bi].volume) bi = i;
      for (int zz = 0; zz < N && !n; zz++)
        for (int xx = 0; xx < N && !n; xx++)
          if (g->lake_of[zz][xx] == bi + 1) n = body_at(g, xx, zz, mark, lx, lz), x = xx, z = zz;
    }
    for (int i = 0; i < n; i++) g->ice[lz[i]][lx[i]] += g->w[lz[i]][lx[i]], g->w[lz[i]][lx[i]] = 0;
    if (n) g->frost_t = RF_FROST_TICKS, g->freezes++;
    ev(g, RF_EV_FREEZE, x, z, (float)n, 0);
    break;
  }
  default: break;
  }
  g->land_version++;
  spawn(g);
}

/* ── the cue a newcomer reads ─────────────────────────────────────────── */
static rf_cue cue(const rf_game *g) {
  if (g->warn_t > 0) return RF_CUE_TREMOR;
  float worst = 0;
  for (int z = 0; z < N; z++)
    for (int x = 0; x < N; x++)
      if (g->leak_glow[z][x] > worst && !g->hole[z][x]) worst = g->leak_glow[z][x];
  if (worst > 0.012f && g->cur.kind == RF_RAISE) return RF_CUE_LEAK;
  /* a hole the water drains through: a stone on it mends it */
  if (g->cur.kind == RF_RAISE)
    for (int z = 0; z < N; z++)
      for (int x = 0; x < N; x++)
        if (g->hole[z][x] && g->leak_glow[z][x] > 0.004f) return RF_CUE_HOLE;
  if (g->spill > g->spill_max * 0.7f && g->calms > 0) return RF_CUE_SPILL_HIGH;
  switch (g->cur.kind) {
  case RF_RAISE: {
    int open = 0;
    for (int i = 0; i < N; i++) open += (g->h[0][i] == 0) + (g->h[N - 1][i] == 0) + (g->h[i][0] == 0) + (g->h[i][N - 1] == 0);
    return open > 0 && g->pieces < 30 ? RF_CUE_BUILD_RING : RF_CUE_NONE;
  }
  case RF_CLOUD: return RF_CUE_CLOUD_INSIDE;
  case RF_EMBER: return g->lakes ? RF_CUE_EMBER_LAKE : RF_CUE_EMBER_DRY;
  case RF_CARVE: return RF_CUE_CARVE;
  case RF_BREAKER: return RF_CUE_BREAKER;
  case RF_FROST: return RF_CUE_FROST;
  default: return RF_CUE_NONE;
  }
}

/* ── the game ────────────────────────────────────────────────────────── */
void rf_new(rf_game *g, uint32_t seed) {
  bool ni = g->no_intro, hq = g->harsh_quake;
  int sl = g->spike_level;
  int64_t best = g->best;
  memset(g, 0, sizeof *g);
  g->no_intro = ni, g->harsh_quake = hq, g->spike_level = sl, g->best = best;
  g->seed = seed, g->rng = seed ? seed : 1;
  for (int i = 0; i < 8; i++) rnd(g);
  g->level = 1;
  g->spill_max = RF_SPILL_MAX;
  g->tremor_cap = tremor_cap(1);
  g->calms = 1;
  g->rain_on_at = 50 * RF_TPS;
  for (int i = 0; i < RF_QUEUE; i++) pick_next(g, &g->next[i], &g->next_shape[i]);
  spawn(g);
  g->drop_lock = true; /* the press that started the game is not a drop */
  g->state = RF_PLAY;
  g->cue = cue(g);
}

/* Three fixed aqueduct puzzles. Cut the dams, close the breaks and
 * leave the spring connected to the cistern. Only the spring adds water. */
void rf_course(rf_game *g, int course) {
  if (course < 1 || course > 3) return;
  rf_new(g, 7300u + (uint32_t)course);
  g->course = course;
  g->intro = INTRO_N;
  g->calms = 0;
  g->spill_max = 18;
  g->rain_on_at = RF_LEVEL_TICKS + 1;
  g->intake_z = course == 1 ? 5 : 3;
  g->tank_z = course == 1 ? 5 : 8;
  for (int z = 0; z < N; z++)
    for (int x = 0; x < N; x++) {
      int dx = x - 6, dz = z - g->intake_z;
      int end = g->tank_z - g->intake_z;
      bool channel = (dx <= 0 && dz == 0) || (dx >= 0 && dz == end) || (dx == 0 && dz >= 0 && dz <= end);
      bool bank = (dx <= 1 && abs(dz) <= 1) || (dx >= -1 && abs(dz-end) <= 1) ||
                  (abs(dx) <= 1 && dz >= 0 && dz <= end);
      g->h[z][x] = x == 0 || x == N-1 ? (bank ? 2 : 0) : channel ? 0 : bank ? 2 : 0;
    }
  g->h[g->intake_z][3] = 2;
  if (course > 1) g->h[6][6] = 2;
  if (course == 3) {
    g->h[3][8] = 0;
    g->h[2][2] = 0; /* the breached north bank */
    g->h[8][9] = 1;
  }
  for (int i = 0; i < RF_QUEUE; i++) pick_next(g, &g->next[i], &g->next_shape[i]);
  spawn(g);
  g->land_version++;
}

static void move_piece(rf_game *g, const rf_input *in) {
  rf_piece *p = &g->cur;
  if (in->to && (in->tx != p->x || in->tz != p->z)) {
    int ox = p->x, oz = p->z;
    p->x = in->tx, p->z = in->tz;
    kick(p);
    if (p->x != ox || p->z != oz) ev(g, RF_EV_MOVE, p->x, p->z, 0, 0);
  }
  if (in->dx || in->dz) {
    int ox = p->x, oz = p->z;
    p->x += in->dx, p->z += in->dz;
    kick(p);
    ev(g, p->x != ox || p->z != oz ? RF_EV_MOVE : RF_EV_BUMP, p->x, p->z, 0, 0);
  }
  if (in->turn) {
    p->rot = (p->rot + (in->turn > 0 ? 1 : 3)) & 3;
    kick(p);
    ev(g, RF_EV_ROTATE, p->x, p->z, 0, 0);
  }
}

void rf_tick(rf_game *g, const rf_input *in) {
  g->nev = 0;
  if (g->state != RF_PLAY) return;
  g->tick++;
  if (g->last_gain_t > 0) g->last_gain_t--;
  rf_input none = { 0 };
  if (!in) in = &none;

  /* a calm: all water gone, the land flat, the spill empty */
  if (in->calm && g->calms > 0) {
    g->calms--;
    memset(g->w, 0, sizeof g->w), memset(g->ice, 0, sizeof g->ice), memset(g->h, 0, sizeof g->h), memset(g->hole, 0, sizeof g->hole);
    memset(g->warn_cells, 0, sizeof g->warn_cells);
    g->warn_t = 0, g->frost_t = 0, g->spill = 0;
    /* the plot is bare: the next pieces are stones for the rim (shown in the queue at once), and the rain holds off */
    g->rebuild = 6;
    for (int i = 0; i < RF_QUEUE; i++) pick_next(g, &g->next[i], &g->next_shape[i]);
    g->cloud_at = g->tick + 8 * RF_TPS;
    if (g->rain_on_at < g->tick + 15 * RF_TPS) g->rain_on_at = g->tick + 15 * RF_TPS;
    g->land_version++;
    ev(g, RF_EV_CALM, N / 2, N / 2, 0, 0);
  }

  move_piece(g, in);
  rf_piece *p = &g->cur;
  if (!in->drop) g->drop_lock = false;
  if (in->drop && !p->fast && !g->drop_lock) {
    p->fast = true;
    float bonus = p->y - rf_landing_y(g, p);
    if (bonus > 0) gain(g, (int64_t)lroundf(bonus * 3.0f) * g->level);
    ev(g, RF_EV_DROP, p->x, p->z, 0, 0);
  }
  p->y -= p->fast ? 0.45f : rf_fall_speed(g) / RF_TPS;
  if (p->y <= rf_landing_y(g, p)) {
    land_piece(g);
    g->drop_lock = in->drop; /* only a held drop carries over to the next piece */
  }

  /* rain */
  if (g->tick >= g->rain_on_at) {
    int every = rf_rain_every(g->level);
    if (g->spike_level == g->level) every = every / 6 > 1 ? every / 6 : 1;
    if (++g->rain_t >= every) {
      g->rain_t = 0;
      int x = (int)(rnd(g) % N), z = (int)(rnd(g) % N);
      float a = 0.10f + 0.04f * rndf(g);
      g->w[z][x] += a, g->rained_total += a;
    }
  }

  /* ice melts */
  if (g->frost_t > 0 && --g->frost_t == 0) {
    for (int z = 0; z < N; z++)
      for (int x = 0; x < N; x++) g->w[z][x] += g->ice[z][x], g->ice[z][x] = 0;
    g->land_version++;
    ev(g, RF_EV_MELT, 0, 0, 0, 0);
  }

  if (g->course) {
    g->w[g->intake_z][RF_SOURCE_X] += 0.035f;
    g->poured_total += 0.035f;
  }
  flow(g);
  if (g->course) {
    float *tank = &g->w[g->tank_z][RF_TANK_X];
    float draw = fminf(*tank, 0.08f);
    *tank -= draw;
    g->delivered += draw;
  }
  find_lakes(g);

  /* the tremor: the land's weight against the cap, telegraphed, then the peaks settle */
  g->land = land_volume(g);
  if (g->warn_t > 0) {
    if (g->land < 0.9f * g->tremor_cap) {
      g->warn_t = 0;
      memset(g->warn_cells, 0, sizeof g->warn_cells);
      ev(g, RF_EV_WARN_OFF, 0, 0, 0, 0);
    } else {
      mark_warn(g);
      if (--g->warn_t == 0) settle(g);
    }
  } else if (g->land >= g->tremor_cap) {
    if (g->harsh_quake) settle(g);
    else {
      g->warn_t = RF_WARN_TICKS, g->quakes_warned++;
      mark_warn(g);
      ev(g, RF_EV_WARN, 0, 0, 0, 0);
    }
  }

  /* holding water scores, once a second */
  if (g->tick % RF_TPS == 0 && g->lakes) gain(g, (int64_t)lroundf(g->lake_volume) * mult(g));
  g->mult = mult(g);

  /* the level clock */
  if (g->course) g->level_t++;
  else if (++g->level_t >= RF_LEVEL_TICKS) {
    g->level_t = 0;
    if (g->max_lakes_level >= 5 && g->calms < RF_CALM_MAX) g->calms++, ev(g, RF_EV_CALM_EARNED, 0, 0, 0, 0);
    g->max_lakes_level = g->lakes;
    if (g->level < RF_LEVEL_MAX) g->level++;
    g->tremor_cap = tremor_cap(g->level);
    ev(g, RF_EV_LEVEL, 0, 0, (float)g->level, 0);
  }

  if (g->spill >= g->spill_max || (g->course && (g->delivered >= RF_TARGET || g->level_t >= RF_LEVEL_TICKS))) {
    g->spill = fminf(g->spill, g->spill_max);
    g->state = RF_OVER;
    ev(g, RF_EV_OVER, 0, 0, 0, 0);
  }
  g->cue = cue(g);
}

uint32_t rf_hash(const rf_game *g) {
  uint32_t h = 2166136261u;
  const uint8_t *b = (const uint8_t *)g->h;
  for (size_t i = 0; i < sizeof g->h; i++) h = (h ^ b[i]) * 16777619u;
  for (int z = 0; z < N; z++)
    for (int x = 0; x < N; x++) h = (h ^ (uint32_t)lroundf(g->w[z][x] * 1000)) * 16777619u;
  h = (h ^ (uint32_t)g->score) * 16777619u;
  h = (h ^ (uint32_t)g->tick) * 16777619u;
  if (g->course) h = (h ^ (uint32_t)lroundf(g->delivered * 1000) ^ (uint32_t)g->course) * 16777619u;
  return h;
}
