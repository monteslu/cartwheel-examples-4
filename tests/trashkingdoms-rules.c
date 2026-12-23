#include "campaign.h"
#include <math.h>
#include <assert.h>
#include <stdio.h>
static void tap(Run *r, int key) { step(r, 1 << key); }
static Run begin(int night) {
  Run r;
  reset(&r, night);
  tap(&r, ORDER);
  assert(r.mode == MAP);
  return r;
}
static void move(Run *r, int i, Point target) {
  r->selected = i;
  r->follow = 0;
  r->cursor = target;
  tap(r, ORDER);
}
static void tick(Run *r) {
  if (r->mode == FIGHT)
    step(r, (r->wind == 10 ? 1 << ORDER : 0) | (r->focus == 100 ? 1 << SPECIAL : 0));
  else if (r->mode == LOOT)
    tap(r, ORDER);
  else
    step(r, 0);
  for (int i = 0; i < 6; i++)
    assert(r->perks[i] >= 0);
  for (int i = 0; i < ARMIES; i++) {
    Point p = r->army[i].pos;
    if (p.x > 845 && p.x < 1035)
      assert(p.y == 176 || p.y == 515 || p.y == 824);
  }
}
int main(void) {
  for (int i = 0; i < 3; i++) {
    Run r = begin(0);
    r.army[0].pos = (Point){650, (float[]){210, 498, 860}[i]};
    move(&r, 0, (Point){1300, r.army[0].pos.y});
    for (int t = 0; t < 280; t++)
      tick(&r);
    assert(r.army[0].pos.x > 845 && r.army[0].pos.x < 1035);
    move(&r, 0, sites[1]);
    for (int t = 0; t < 300; t++)
      tick(&r);
    assert(r.army[0].pos.x < 845);
  }
  Run r = begin(0);
  tap(&r, PLAN);
  tap(&r, BACK);
  assert(r.selected == 1);
  tap(&r, SPECIAL);
  assert(r.stock == 0 && r.army[1].boost == 360);
  move(&r, 1, sites[2]);
  r.heldKeys = 1 << CLOSER;
  for (int t = 0; t < 150; t++)
    tick(&r);
  assert(r.zoom == 365 && r.clock == 0 && r.army[1].travel == 0);
  r.heldKeys = 0;
  tap(&r, PLAN);
  assert(r.army[1].travel > 0);
  r = begin(0);
  r.army[3].pos = r.army[0].pos;
  tick(&r);
  assert(r.mode == CONTACT && r.support >= 0 && count(&r, 0) == 3);
  Run paired = r;
  tap(&paired, SPECIAL);
  assert(paired.mode == MAP && paired.routed && !paired.army[3].active && paired.stock == 0);
  tap(&r, ORDER);
  tap(&r, BACK);
  assert(r.u[0].kind == SKUNK && r.rotate == 120);
  tap(&r, BACK);
  assert(r.u[0].kind == SKUNK);
  r = begin(0);
  r.army[3].pos = sites[KEEP];
  for (int t = 0; t < 360; t++)
    tick(&r);
  assert(r.mode == LOST);
  tap(&r, ORDER);
  assert(r.mode == MAP && r.breach == 0);
  for (int night = 0; night < 9; night++) {
    r = begin(night);
    tap(&r, PLAN);
    move(&r, 0, sites[0]);
    move(&r, 1, sites[2]);
    move(&r, 2, sites[1]);
    tap(&r, PLAN);
    int marched = 0, sent = 0;
    for (int t = 0; t < 12000 && r.mode != WON && r.mode != LOST; t++) {
      if (r.mode == MAP && r.held >= 3 && !marched) {
        move(&r, 0, sites[MILL]);
        marched = 1;
      }
      if (r.mode == MAP && r.held >= 3 && r.clock > 1510 && !sent) {
        move(&r, 1, sites[MILL]);
        sent = 1;
      }
      tick(&r);
    }
    assert(r.mode == WON && r.held >= 3 && r.parries > 0 && r.clashes >= 2);
    tap(&r, ORDER);
    assert(r.mode == MAP && r.night == night + 1 && r.held == 0);
  }
  puts("ok   all bridges, redirects, pause, zoom, rally, support, rotation, defeat, retry and nine sieges");
}
