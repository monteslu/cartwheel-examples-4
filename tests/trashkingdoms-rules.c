#include "campaign.h"
#include <math.h>
#include <assert.h>
#include <stdio.h>
static void tap(Run *r, int key) { step(r, 1 << key); }
static Run begin(int night) {
  Run r;
  reset(&r, night);
  tap(&r, ORDER);
  assert(r.mode == STORY);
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
static Run skirmish(int team, Point p) {
  Run r = begin(0);
  r.army[team].pos = r.army[team].goal = p;
  r.army[3].pos = p;
  tick(&r);
  assert(r.mode == CONTACT);
  tap(&r, ORDER);
  assert(r.mode == FIGHT);
  return r;
}
static void tactics(void) {
  Run r = begin(0);
  r.army[0].pos = r.army[0].goal = r.army[3].pos = (Point){820, 410};
  tick(&r);
  tap(&r, PLAN);
  assert(r.mode == FIGHT && r.tactics && !r.bridge && r.center.x < 845);
  r = skirmish(1, (Point){940, 176});
  assert(r.bridge && terrain(&r, 2) == WATER && terrain(&r, 9) == DECK);
  assert(routeCell(&r, 1, 5) == -1);
  tap(&r, PLAN);
  int cd = r.u[0].cd;
  tap(&r, UP);
  tap(&r, ORDER);
  assert(!r.orders);
  tap(&r, DOWN);
  tap(&r, RIGHT);
  tap(&r, RIGHT);
  tap(&r, ORDER);
  assert(r.u[0].mark == 3);
  tap(&r, BACK);
  tap(&r, LEFT);
  tap(&r, ORDER);
  assert(r.orders == 2 && r.u[0].cd == cd && r.u[1].goal == 0);
  tap(&r, PLAN);
  assert(r.u[1].cell == 0 && reach(&r, 1) == 6);
  for (int t = 1; t < 35; t++)
    tick(&r);
  assert(r.u[3].cell == 10 && r.bonus & PULL);
  for (int t = 0; t < 17; t++)
    tick(&r);
  assert(r.bonus & HIGH);
  for (int frame = 0; frame < 1200 && r.mode == FIGHT; frame++)
    tick(&r);
  assert(r.mode == LOOT && r.recruit == RAT);
  tap(&r, SPECIAL);
  assert(r.mode == MAP && r.crew[1][2] == RAT);
  tap(&r, PLAN);
  tap(&r, SPECIAL);
  assert(r.editing);
  tap(&r, ORDER);
  tap(&r, DOWN);
  tap(&r, ORDER);
  tap(&r, BACK);
  assert(!r.editing && r.crew[0][0] == GOOSE && r.crew[1][0] == KING);
  tap(&r, PLAN);
  r.army[4].pos = r.army[1].pos;
  tick(&r);
  assert(r.mode == CONTACT && r.u[2].kind == RAT && r.u[2].hp > 0);
  tap(&r, ORDER);
  r.u[2].cd = 1;
  r.u[2].cell = r.u[2].goal = 10;
  int supplies = r.stock;
  tick(&r);
  assert(r.stock == supplies + 1);
  r = skirmish(1, (Point){750, 410});
  assert(!r.bridge && r.relief >= 0);
  tap(&r, PLAN);
  tap(&r, SPECIAL);
  assert(r.joining && r.stock == 0 && count(&r, 0) == 2);
  tap(&r, PLAN);
  for (int t = 0; t < 110; t++)
    tick(&r);
  assert(!r.joining && r.support >= 0 && count(&r, 0) == 3);
  r = skirmish(0, (Point){620, 480});
  r.u[0].cell = r.u[0].goal = 12;
  r.u[1].cell = r.u[1].goal = 10;
  r.u[0].cd = 1;
  tick(&r);
  assert(r.bonus & FLANK);
  r = skirmish(1, (Point){720, 410});
  tap(&r, PLAN);
  tap(&r, LEFT);
  tap(&r, DOWN);
  tap(&r, ORDER);
  tap(&r, PLAN);
  for (int t = 1; t < 35; t++)
    tick(&r);
  assert(r.bonus & AMBUSH);
  r = skirmish(2, (Point){725, 410});
  r.u[1].cell = r.u[1].goal = 8;
  r.enemy = 3;
  r.target = 1;
  r.wind = 1;
  r.u[3].cell = r.u[3].goal = 10;
  tick(&r);
  assert(r.bonus == BLOCK && r.u[0].hp < r.u[0].max && r.u[1].hp == r.u[1].max);
  puts("ok   focus, bridge choke, plunger pull, elevation, recruitment, swaps, relief, flank, ambush and "
       "interception");
}
static void missions(void) {
  Run r = begin(LAUNDRY);
  for (int i = TEAMS; i < ARMIES; i++)
    r.army[i].active = 0;
  r.army[0].pos = r.army[0].goal = sites[0];
  r.army[1].pos = r.army[1].goal = sites[MILL];
  for (int j = 0; j < 960; j++)
    tick(&r);
  assert(r.evidence == 1 && !r.siege && r.mode == MAP);
  r.army[2].pos = r.army[2].goal = sites[3];
  for (int j = 0; j < 120; j++)
    tick(&r);
  assert(r.evidence == 3 && r.mode == CONTACT && r.u[3].kind == DOG);
  r = begin(COURT);
  for (int i = TEAMS; i < ARMIES; i++)
    r.army[i].active = 0;
  r.army[0].pos = r.army[0].goal = sites[0];
  r.army[1].pos = r.army[1].goal = sites[3];
  for (int j = 0; j < 120; j++)
    tick(&r);
  assert(r.cargo[0] == 1 && r.cargo[1] == 2 && !r.evidence && !clue(&r, 0));
  r.army[3].active = 1;
  r.army[3].pos = sites[0];
  tick(&r);
  assert(r.mode == CONTACT);
  tap(&r, ORDER);
  for (int i = 0; i < 3; i++)
    r.u[i].hp = 0;
  r.delay = 1;
  tick(&r);
  assert(r.mode == MAP && !r.army[0].active && clue(&r, 0) == 1 && !r.cargo[0]);
  r.army[3].active = 0;
  r.army[1].pos = r.army[1].goal = sites[MILL];
  tap(&r, PLAN);
  assert(r.evidence == 2 && !r.siege);
  r.army[2].pos = r.army[2].goal = sites[0];
  tick(&r);
  assert(r.cargo[2] == 1);
  r.army[2].pos = r.army[2].goal = sites[MILL];
  tick(&r);
  assert(r.mode == CONTACT && r.evidence == 3 && r.u[3].kind == BOAR);
  puts("ok   both socks, witness pickup, rescue after a lost escort and trial");
}
static void expedition(void) {
  // A v0.11.0 unlock of night four is still stored as the integer 3.
  Run saved;
  reset(&saved, 3);
  assert(saved.mode == TITLE && saved.chapter == FONDUE);
  tap(&saved, ORDER);
  assert(saved.mode == STORY && saved.night == 3);
  Run r = begin(FONDUE);
  for (int i = TEAMS; i < ARMIES; i++)
    r.army[i].active = 0;
  r.owner[2] = r.owner[3] = 1;
  for (int i = 0; i < 119; i++)
    tick(&r);
  assert(!r.siege && r.progress == 119);
  r.owner[2] = -1;
  tick(&r);
  assert(!r.progress);
  r.owner[2] = 1;
  for (int i = 0; i < 120; i++)
    tick(&r);
  assert(r.siege == 900);
  r = begin(FREEZE);
  r.owner[0] = r.owner[3] = 1;
  r.army[0].pos = r.army[0].goal = sites[0];
  tick(&r);
  assert(r.progress == 2);
  r.army[2].pos = r.army[2].goal = sites[3];
  tick(&r);
  assert(r.progress == 6);
  for (int i = 0; i < TEAMS; i++)
    r.army[i].pos = r.army[i].goal = sites[KEEP];
  tick(&r);
  assert(r.progress == 5);
  r = begin(LUNA);
  r.clashes = 3;
  tick(&r);
  assert(!r.siege);
  r.owner[0] = 1;
  tick(&r);
  assert(r.siege == 900);
  for (int ch = FONDUE; ch <= LUNA; ch++) {
    r = begin(ch);
    r.army[3].pos = r.army[0].pos;
    tick(&r);
    tap(&r, PLAN);
    assert(r.tactics && r.treat == 8);
    r.u[0].hp -= 48;
    tap(&r, LEFT);
    tap(&r, ORDER);
    tap(&r, PLAN);
    for (int i = 0; i < 12; i++)
      tick(&r);
    assert(r.treat == -1 && r.treatTime);
    if (ch == FONDUE)
      assert(r.u[0].hp == r.u[0].max - 16);
    if (ch == FREEZE) {
      assert(r.guard == 90);
      tap(&r, ORDER);
      assert(r.guard == 89);
    }
    if (ch == LUNA)
      assert(r.focus == 100);
    for (int i = TEAMS; i < ARMIES; i++)
      for (int j = 0; j < 2; j++)
        assert(opponent(raider(i), j, ch) != opponent(8, 0, ch));
  }
  puts("ok   both valves, heating, cooling, lunar lock and one-use pickups");
}
int main(void) {
  expedition();
  missions();
  tactics();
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
  tap(&r, PLAN);
  tap(&r, SPECIAL);
  assert(r.stock == 0 && r.army[1].boost == 359);
  tap(&r, PLAN);
  move(&r, 1, sites[2]);
  r.heldKeys = 1 << CLOSER;
  for (int t = 0; t < 150; t++)
    tick(&r);
  assert(r.zoom == 365 && r.clock == 2 && r.army[1].travel == 0);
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
  assert(r.mode == STORY);
  tap(&r, ORDER);
  assert(r.mode == MAP && r.breach == 0);
  for (int night = 0; night < 12; night++) {
    r = begin(night);
    tap(&r, PLAN);
    move(&r, 0, sites[0]);
    move(&r, 1, sites[2]);
    move(&r, 2, sites[r.chapter ? 3 : 1]);
    tap(&r, PLAN);
    int marched = 0, sent = 0;
    for (int t = 0; t < 12000 && r.mode != WON && r.mode != LOST; t++) {
      if (r.mode == MAP &&
          (r.chapter == FREEZE ? r.progress == 800
           : r.chapter         ? r.owner[0] == 1
                               : r.held >= 3) &&
          !marched) {
        move(&r, 0, sites[MILL]);
        marched = 1;
      }
      if (r.mode == MAP && !sent &&
          (r.chapter >= FONDUE ? r.siege == 900
           : r.chapter         ? r.owner[3] == 1
                               : r.held >= 3 && r.clock > 1510)) {
        move(&r, r.chapter ? 2 : 1, sites[MILL]);
        sent = 1;
      }
      tick(&r);
    }
    assert(r.mode == WON &&
           (r.chapter >= FONDUE ? r.siege == 900
            : r.chapter         ? r.evidence == 3
                                : r.held >= 3) &&
           r.parries > 0 && r.clashes >= 2);
    tap(&r, ORDER);
    assert(r.mode == STORY && r.night == night + 1 && r.held == 0);
  }
  puts("ok   all bridges, redirects, pause, zoom, rally, support, rotation, defeat, retry and twelve nights");
}
