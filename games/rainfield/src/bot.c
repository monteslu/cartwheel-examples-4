/* rainfield's newcomer bot (bot.h). */
#include "bot.h"

#include <string.h>

#define N RF_N

void rf_bot_init(rf_bot *b, int pace) {
  memset(b, 0, sizeof *b);
  b->pace = pace > 0 ? pace : 8;
  b->piece_seen = -1;
}

void rf_bot_competent(rf_bot *b) {
  b->competent = true;
  b->pace = 4;
}

static bool edge(int x, int z) { return x == 0 || z == 0 || x == N - 1 || z == N - 1; }

/* the footprint of the current piece at (x, z, rot), or false when a cell is off the board */
static bool cells_at(const rf_game *g, int x, int z, int rot, int *cx, int *cz, int *n) {
  int ox[4], oz[4];
  *n = rf_shape_cells(g->cur.kind, g->cur.shape, rot, ox, oz);
  for (int i = 0; i < *n; i++) {
    cx[i] = x + ox[i], cz[i] = z + oz[i];
    if (cx[i] < 0 || cz[i] < 0 || cx[i] >= N || cz[i] >= N) return false;
  }
  return true;
}

static float score_raise(const rf_game *g, const int *cx, const int *cz, int n) {
  /* the rim's lowest height: the ring goes up a course at a time */
  int lo = 99;
  for (int z = 0; z < N; z++)
    for (int x = 0; x < N; x++)
      if (edge(x, z) && g->h[z][x] < lo) lo = g->h[z][x];
  float s = 0;
  for (int i = 0; i < n; i++) {
    int x = cx[i], z = cz[i];
    float leak = g->leak_glow[z][x];
    if (g->hole[z][x]) s += 60 + (g->cue == RF_CUE_HOLE ? 40 + leak * 2000 : 0); /* mend a hole, first the one draining */
    if (g->cue == RF_CUE_LEAK && leak > 0.008f) s += 80 + leak * 2000;
    if (edge(x, z)) s += g->h[z][x] == lo ? 20 : 4 - 3 * (g->h[z][x] - lo);
    else s -= 12 + g->w[z][x] * 4;
    if (g->warn_cells[z][x]) s -= 30;
    if (g->h[z][x] >= 3) s -= 15;
  }
  return s;
}

static void plan(rf_bot *b, const rf_game *g) {
  const rf_piece *p = &g->cur;
  int best_x = p->x, best_z = p->z, best_r = p->rot;
  float best = -1e9f;
  int cx[4], cz[4], n;
  for (int r = 0; r < 4; r++)
    for (int z = 0; z < N; z++)
      for (int x = 0; x < N; x++) {
        if (!cells_at(g, x, z, r, cx, cz, &n)) continue;
        float s = 0;
        switch (p->kind) {
        case RF_RAISE: s = score_raise(g, cx, cz, n); break;
        case RF_CLOUD:
          /* inside the ring, where it is lowest and farthest from the rim */
          for (int i = 0; i < n; i++) {
            int ex = cx[i] < N - 1 - cx[i] ? cx[i] : N - 1 - cx[i], ez = cz[i] < N - 1 - cz[i] ? cz[i] : N - 1 - cz[i];
            int d = ex < ez ? ex : ez;
            s += (float)d * 3 - rf_ground(g, cx[i], cz[i]) * 2 - (g->hole[cz[i]][cx[i]] ? 50 : 0);
          }
          break;
        case RF_EMBER:
          if (g->cue == RF_CUE_EMBER_LAKE) s = g->lake_of[cz[0]][cx[0]] ? g->lake[g->lake_of[cz[0]][cx[0]] - 1].volume * 10 + g->w[cz[0]][cx[0]] : -100;
          else s = (g->h[cz[0]][cx[0]] == 0 && !edge(cx[0], cz[0])) ? 10 - (float)(cx[0] + cz[0]) * 0.01f : -10; /* dry: somewhere harmless */
          break;
        case RF_CARVE:
          for (int i = 0; i < n; i++) {
            int x = cx[i], z = cz[i];
            s += g->warn_cells[z][x] ? 30 : 0;
            s += edge(x, z) ? -40 : (float)g->h[z][x] * 3;
            s -= g->w[z][x] * 5;
          }
          break;
        case RF_BREAKER: {
          int x = cx[0], z = cz[0];
          /* away from water: a dry tall cell inside, never the rim */
          s = (g->warn_cells[z][x] ? 30 : 0) + (float)g->h[z][x] * 2 - (edge(x, z) ? 60 : 0) - (g->w[z][x] > 0.01f ? 80 : 0);
          for (int d = 0; d < 4; d++) {
            int nx = x + (d == 0) - (d == 1), nz = z + (d == 2) - (d == 3);
            if (nx >= 0 && nz >= 0 && nx < N && nz < N) s -= g->w[nz][nx] > 0.01f ? 40 : 0;
          }
          break;
        }
        case RF_FROST:
          s = g->lake_of[cz[0]][cx[0]] ? g->lake[g->lake_of[cz[0]][cx[0]] - 1].volume : 0;
          break;
        default: break;
        }
        /* a newcomer prefers the nearest of equal choices */
        int dist = (x > p->x ? x - p->x : p->x - x) + (z > p->z ? z - p->z : p->z - z) + (r != p->rot);
        s -= (float)dist * 0.05f;
        if (s > best) best = s, best_x = x, best_z = z, best_r = r;
      }
  b->tx = best_x, b->tz = best_z, b->trot = best_r;
  b->planned = true;
}

void rf_bot_step(rf_bot *b, const rf_game *g, rf_input *out) {
  memset(out, 0, sizeof *out);
  if (g->state != RF_PLAY) return;
  if (b->passive) return;
  if (b->idle) {
    out->drop = (g->tick & 1) != 0; /* pressed afresh for every piece */
    return;
  }
  if (g->pieces != b->piece_seen) {
    b->piece_seen = g->pieces;
    b->planned = false;
    b->wait = b->pace * 2; /* a moment to read the new piece */
  }
  /* the spill nearly full and a calm in hand: use it */
  if (g->spill > g->spill_max * 0.8f && g->calms > 0) {
    out->calm = true;
    b->calms_used++;
    return;
  }
  if (b->wait > 0) { b->wait--; return; }
  if (!b->planned) plan(b, g);
  const rf_piece *p = &g->cur;
  if (p->fast) return;
  if (p->rot != b->trot) {
    out->turn = 1;
    b->wait = b->pace;
    return;
  }
  if (p->x != b->tx || p->z != b->tz) {
    if (p->x != b->tx) out->dx = b->tx > p->x ? 1 : -1;
    else out->dz = b->tz > p->z ? 1 : -1;
    b->wait = b->pace;
    return;
  }
  out->drop = true;
}
