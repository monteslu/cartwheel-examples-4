#include "worlds.h"
#include <assert.h>
#include <stdio.h>

static gs_world g;

static void advance(int ticks) {
  for (int t = 0; t < ticks; t++) {
    gs_tick(&g);
    g.nev = 0;
  }
}

int main(void) {
  const int worlds[] = {3, 10, 15, 20};
  for (int i = 0; i < 4; i++) {
    gw_make(&g, worlds[i] - 1);
    int x = g.spring_x + 5, z = g.spring_z + 20;
    assert(g.spring_x > 0 && g.discharge > 0);
    advance(600);
    printf("world %d downstream %.3f\n", worlds[i], g.w[z][x]);
    assert(g.w[z][x] > GS_WET);
    assert(g.w[GS_W - 1 - z][GS_W - 1 - x] > GS_WET);
  }
  gw_make(&g, 0);
  assert(!g.spring_x);
  /* Give the player reach and mana at a bend, then use ordinary
   * land edits to impound one stream. Leave its twin open. */
  gw_make(&g, 2);
  int x = g.spring_x + 4, z = g.spring_z + 10;
  advance(300);
  for (int u = x - 2; u <= x + 2; u++) {
    g.reach[0][z][u] = 255;
    g.mana[0] = 10000;
    assert(gs_shape(&g, 0, u, z, 1, true) > 0);
  }
  advance(240);
  float pool = g.w[z-3][x], open = g.w[GS_W-z+2][GS_W-1-x];
  printf("dam %.3f, open %.3f\n", pool, open);
  assert(pool > open + 0.2f);
  for (int u = x - 1; u <= x + 1; u++) {
    g.reach[0][z][u] = 255;
    g.mana[0] = 10000;
    assert(gs_shape(&g, 0, u, z, -1, true) > 0);
  }
  advance(180);
  printf("breached %.3f\n", g.w[z-3][x]);
  assert(g.w[z-3][x] < pool - 0.1f);
}
