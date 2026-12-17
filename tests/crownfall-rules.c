// Run the same reactive opponent against three strengths on the same 100 boards.
#include "match.h"
#include <assert.h>
#include <stdio.h>
#include <math.h>
static void matches(void) {
  for (int n = 0; n < 12; n++) {
    Match g;
    new_match(&g, 23 + n, 0);
    Pad pads[4] = {0};
    int rounds = 0, level = -1;
    for (int t = 0; t < 60 * 90 * 9 && g.state != WON; t++) {
      tick(&g, pads);
      assert(g.alive >= 1 && g.alive <= 4);
      assert(g.skill >= level && g.skill == (g.round > 7 ? 6 : g.round - 1));
      level = g.skill;
      if (g.state == RESULT && !g.time)
        rounds++;
    }
    assert(g.state == WON && g.l[g.winner].wins == SCORE);
    assert(rounds + 1 == g.round && g.round >= 3 && g.round <= 9);
  }
}
static void seats(void) {
  Match g;
  new_match(&g, 823, 1);
  Pad p[4] = {0};
  for (int i = 0; i < 4; i++)
    p[i].join = true;
  for (int i = 0; i < 20; i++)
    tick(&g, p);
  for (int i = 0; i < 4; i++)
    assert(g.l[i].human);
  g.state = LIVE;
  g.ball = (Pt){420, 345};
  g.v = (Pt){0, -720};
  p[0].grab = true;
  tick(&g, p);
  assert(g.caught == 0);
  p[0].tilt = -1;
  for (int i = 0; i < 15; i++)
    tick(&g, p);
  Pt dir = aim(&g);
  p[0].grab = false;
  tick(&g, p);
  assert(g.caught == -1 && g.charged && g.l[0].cool == 420);
  assert(fabsf(dir.x * g.v.y - dir.y * g.v.x) < .01f);
  for (int i = 0; i < 39; i++)
    tick(&g, p);
  assert(g.broken > 1 && !g.charged);
}
// Keep all four humans idle, with the ball between them. No clock transition
// may remove a stone, shrink a shield or change the ball's heading.
static void endurance(void) {
  Match g;
  new_match(&g, 123, 15);
  g.state = LIVE;
  g.v = (Pt){720, 0};
  Pad p[4] = {0};
  for (int i = 0; i < 60 * 120; i++)
    tick(&g, p);
  assert(g.alive == 4 && g.broken == 0 && g.returns == 0 && g.v.y == 0);
  for (int i = 0; i < 4; i++) {
    assert(g.l[i].shield.length == 138);
    int runes[SMITE + 1] = {0};
    for (int j = 0; j < WALL; j++) {
      assert(g.l[i].wall[j].hp);
      runes[g.l[i].wall[j].rune]++;
    }
    for (int n = WIDE; n <= SMITE; n++)
      assert(runes[n] == 2);
  }
}
static void drops(void) {
  Pad p[4] = {0};
  for (int kind = WIDE; kind <= SMITE; kind++)
    for (int dodge = 0; dodge <= 1; dodge++) {
      Match g;
      new_match(&g, 92, 15);
      g.state = LIVE;
      Lord *l = &g.l[0];
      for (int i = 0; i < 6; i++)
        l->wall[i].hp = 0;
      g.items[0] =
          (Orb){.kind = kind, .to = 0, .from = 3, .p = {420, 550}, .gate = {420, 310}, .v = {0, -1}, .distance = 240};
      p[0].slide = dodge;
      for (int t = 0; t < 100; t++)
        tick(&g, p);
      assert(!g.items[0].kind && g.claims == 1 - dodge && g.missed == dodge);
      assert((l->size_ticks > 0) == (!dodge && kind == WIDE));
      assert((l->size_ticks < 0) == (!dodge && kind == SMALL));
      assert((l->fire > 0) == (!dodge && kind == FIRE));
      assert((l->ammo == 2) == (!dodge && kind == BOLT));
      assert((l->smite == 2) == (!dodge && kind == SMITE));
      assert(l->wall[3].hp == (!dodge && kind == MEND) && !l->wall[4].hp);
      for (int t = 0; t < 720; t++)
        tick(&g, p);
      assert(!l->fire && !l->size_ticks);
    }
}
static void shots(void) {
  for (int block = 0; block <= 2; block++) {
    Match g;
    new_match(&g, 93, 15);
    g.state = LIVE;
    g.l[0].ammo = 1;
    Pad p[4] = {0};
    assert(target_for(&g, 0) == 3);
    p[0].cast = true;
    tick(&g, p);
    assert(g.items[0].kind == SHOT && !g.l[0].ammo);
    if (block)
      g.l[3].s = g.items[0].lane;
    else
      g.l[3].s = 660;
    p[0].cast = false;
    for (int t = 0; t < 80; t++) {
      p[3].grab = block == 2 && t == 32;
      tick(&g, p);
    }
    assert(g.blocked == !!block && (g.broken > 0) == !block);
    assert(g.l[3].ammo == (block == 2));
    g.l[0].s = 640;
    tick(&g, p);
    assert(target_for(&g, 0) == 1);
  }
}
int main(void) {
  endurance();
  drops();
  shots();
  matches();
  seats();
  int last_win = 101, last_defense = -1;
  for (int skill = 0; skill < 7; skill += 3) {
    int win = 0, alive = 0, seconds = 0, defenses = 0, avg = 0, cs = 0, worst = 0;
    for (int k = 0; k < 100; k++) {
      Match g;
      new_match(&g, k + 190, 1);
      Pad p[4] = {0};
      g.skill = skill;
      float target = 360;
      for (int t = 0; t < 12000 && g.state < RESULT; t++) {
        if (t % 10 == 0)
          target = (g.ball.x > 505 && g.ball.y < 400) ? 710 - g.ball.y : g.ball.x - 65;
        p[0].slide = fminf(1, fmaxf(-1, (target - g.l[0].s) / 45));
        p[0].grab = g.caught < 0;
        p[0].cast = true;
        tick(&g, p);
        if (g.l[0].alive)
          alive++;
        if (g.caught == 0)
          cs++;
      }
      assert(g.state == RESULT && g.age < 150 * 60);
      if (g.winner == 0)
        win++;
      defenses += g.l[0].hits;
      avg += g.l[1].hits + g.l[2].hits + g.l[3].hits;
      if (g.age > worst)
        worst = g.age;
      seconds += g.age;
    }
    assert(win < last_win && avg > last_defense && cs > 0);
    last_win = win;
    last_defense = avg;
    if (skill == 0)
      assert(win >= 35);
    printf("skill %d win %d/100 active %d avg time %d worst %d hits %d cpu %d grabs %d\n", skill, win, alive / 6000,
           seconds / 6000, worst / 60, defenses / 100, avg / 300, cs);
  }
}
