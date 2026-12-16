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
int main(void) {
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
      assert(g.state == RESULT && g.age < 70 * 60);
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
