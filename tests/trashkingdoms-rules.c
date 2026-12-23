#include "campaign.h"
#include <assert.h>
#include <stdio.h>

static void tap(Run *r, int key) { step(r, 1 << key); }
static Run campaign(int night, int choices, int play) {
  Run r;
  reset(&r, night);
  tap(&r, ORDER);
  for (int stage = 0; stage < 5; stage++) {
    assert(r.mode == MAP && r.stage == stage);
    if ((choices >> stage) & 1)
      tap(&r, DOWN);
    tap(&r, ORDER);
    assert(r.mode == LINEUP);
    tap(&r, ORDER);
    assert(r.mode == FIGHT);
    int t = 0;
    while (r.mode == FIGHT) {
      int keys = play && threat(&r) && r.wind == 9 ? 1 << ORDER : 0;
      if (play && r.focus == 100)
        keys |= 1 << SPECIAL;
      step(&r, keys);
      assert(++t < 3600);
      assert(r.focus >= 0 && r.focus <= 100);
      for (int j = 0; j < 6; j++)
        assert(r.u[j].hp >= 0 && r.u[j].hp <= r.u[j].max);
    }
    if (r.mode != LOOT)
      break;
    int p = bonus(&r), old = r.perks[p];
    assert(r.offers[0] != r.offers[1] && r.offers[0] != r.offers[2] && r.offers[1] != r.offers[2]);
    if (!play || !(choices & (1 << stage)))
      tap(&r, RIGHT);
    tap(&r, ORDER);
    assert(r.perks[p] > old);
    assert(r.squad[0] != r.squad[1] && r.squad[1] != r.squad[2] && r.squad[0] != r.squad[2]);
  }
  return r;
}
int main(void) {
  for (int mask = 0; mask < 16; mask++) {
    Run r = campaign(0, mask, 1);
    assert(r.mode == WON && r.stage == 4 && r.parries > 0);
    tap(&r, ORDER);
    assert(r.mode == MAP && r.stage == 0 && r.night == 1 && r.parries == 0);
  }
  for (int night = 1; night <= 8; night++) {
    Run r = campaign(night, 0, 1);
    assert(r.mode == WON);
  }
  Run r = campaign(0, 0, 0);
  assert(r.mode == LOST);
  tap(&r, ORDER);
  assert(r.mode == MAP && r.stage == 0 && r.parries == 0);
  tap(&r, ORDER);
  tap(&r, DOWN);
  assert(r.squad[0] == SKUNK && r.squad[1] == KING);
  tap(&r, BACK);
  assert(r.mode == MAP);
  tap(&r, ORDER);
  tap(&r, ORDER);
  while (r.enemy < 0)
    step(&r, 0);
  int hp = r.u[0].hp;
  tap(&r, ORDER);
  while (r.enemy >= 0)
    step(&r, 0);
  assert(!r.parries && r.u[0].hp < hp);
  int before = r.u[0].hp;
  tap(&r, BACK);
  assert(r.rotate == 120 && r.u[2].hp == before && r.u[0].kind == KING);
  tap(&r, BACK);
  assert(r.u[0].kind == KING);
  puts("ok   16 paths, escalating nights, upgrades, swaps, early guard, defeat and restart");
}
